#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <esp_random.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <string.h>
#include "Legacy.h"
#include "ServoOutput.h"
#include "WebAssets.h"

WebServer server(80);
ServoOutput output;
Harnet::Controller controller(output);
SemaphoreHandle_t controlMutex=nullptr;
uint32_t bootId=0;
bool networkReady=false,controllerReady=false;
char serialLine[20]={};
uint8_t serialLength=0;
bool serialOverflow=false;
bool loggedBusy=false;
uint8_t loggedPhase=0;
Harnet::Action loggedAction=Harnet::Action::None;

void noCache() {
  server.sendHeader("Cache-Control","no-store");
  server.sendHeader("X-Content-Type-Options","nosniff");
}
void sendError(int code,const char* error) {
  noCache();server.send(code,"application/json",String("{\"error\":\"")+error+"\"}");
}
bool lockControl() {
  if(controlMutex&&xSemaphoreTake(controlMutex,pdMS_TO_TICKS(50))==pdTRUE)return true;
  sendError(503,"controller_unavailable");return false;
}
void sendStatus() {
  if(!lockControl())return;
  controller.tick(millis());const Harnet::Snapshot status=controller.snapshot();
  xSemaphoreGive(controlMutex);
  String json;json.reserve(1200);
  json="{\"mode\":\"oth_legacy\",\"api_version\":3,\"boot\":"+String(bootId);
  json+=",\"revision\":"+String(status.revision);
  json+=",\"owner\":\""+String(Harnet::ownerName(status.owner))+"\"";
  json+=",\"busy\":";json+=status.busy?"true":"false";
  json+=",\"fault\":";json+=status.fault?"true":"false";
  json+=",\"action\":\""+String(Harnet::actionName(status.action))+"\"";
  json+=",\"last_action\":\""+String(Harnet::actionName(status.lastAction))+"\"";
  json+=",\"phase\":\""+String(Harnet::phaseName(status.phase))+"\"";
  json+=",\"phase_index\":"+String(status.phaseIndex)+",\"phase_count\":"+String(status.phaseCount);
  json+=",\"elapsed_ms\":"+String(status.elapsedMs)+",\"duration_ms\":"+String(status.durationMs);
  json+=",\"expected\":\""+String(status.busy?Harnet::phaseExpected(status.phase,status.action):
    Harnet::actionExpected(status.lastAction))+"\"";
  json+=",\"cursor\":"+String(status.cursor)+",\"total\":"+String(status.count);
  json+=",\"active_mask\":"+String(status.frame.active);
  json+=",\"reason\":\""+String(status.reason)+"\"}";
  noCache();server.send(200,"application/json",json);
}
void sendResult(Harnet::Result result) {
  if(result==Harnet::Result::Ok){sendStatus();return;}
  sendError(result==Harnet::Result::HardwareError?503:
    result==Harnet::Result::InvalidAction?422:409,Harnet::resultName(result));
}
bool formHas(int count) {
  if(server.args()!=count)return false;
  for(int i=0;i<count;++i) {
    if(server.arg(i).length()>20)return false;
    for(int j=0;j<i;++j)if(server.argName(i)==server.argName(j))return false;
  }
  return true;
}
bool numberArg(const char* name,uint32_t& value) {
  if(!server.hasArg(name))return false;
  const String text=server.arg(name);
  return text.length()<=10&&Harnet::parseNumber(text.c_str(),value)&&value;
}
void connectControl() {
  uint32_t client;
  if(!formHas(1)||!numberArg("client",client)){sendError(400,"bad_request");return;}
  if(!lockControl())return;
  const auto result=controller.connect(client,millis());
  const uint32_t session=controller.session(),seq=controller.sequence();
  xSemaphoreGive(controlMutex);
  if(result!=Harnet::Result::Ok){sendResult(result);return;}
  noCache();server.send(200,"application/json",String("{\"session\":")+session+
    ",\"sequence\":"+seq+",\"boot\":"+bootId+"}");
}
void heartbeat() {
  uint32_t session;
  if(!formHas(1)||!numberArg("session",session)){sendError(400,"bad_request");return;}
  if(!lockControl())return;
  const auto result=controller.heartbeat(session,millis());
  xSemaphoreGive(controlMutex);sendResult(result);
}
void command() {
  uint32_t session,seq;Harnet::Action action;
  if(!formHas(3)||!numberArg("session",session)||!numberArg("seq",seq)||
     !server.hasArg("action")||!Harnet::parseAction(server.arg("action").c_str(),action)) {
    sendError(400,"bad_command");return;
  }
  if(!lockControl())return;
  const auto result=controller.command(session,seq,action,millis());
  xSemaphoreGive(controlMutex);sendResult(result);
}
void stopAll() {
  if(!formHas(0)){sendError(400,"bad_request");return;}
  if(!lockControl())return;
  controller.stop();xSemaphoreGive(controlMutex);sendStatus();
}
void controlTask(void*) {
  TickType_t last=xTaskGetTickCount();
  for(;;) {
    if(xSemaphoreTake(controlMutex,pdMS_TO_TICKS(5))==pdTRUE) {
      controller.tick(millis());xSemaphoreGive(controlMutex);
    }
    vTaskDelayUntil(&last,pdMS_TO_TICKS(Config::kTickMs));
  }
}
void handleSerialLine() {
  serialLine[serialLength]='\0';
  if(serialOverflow){Serial.println("Command too long. Use go, ruka, leg_fr, leg_rr, leg_rl, left, right or stop.");return;}
  char* text=serialLine;
  while(*text==' '||*text=='\t')++text;
  char* end=text+strlen(text);
  while(end>text&&(end[-1]==' '||end[-1]=='\t'))*--end='\0';
  if(!*text)return;
  if(!controllerReady){Serial.println("Controller initialization failed. Outputs stay off.");return;}
  const bool stopping=strcmp(text,"stop")==0;
  Harnet::Action action;
  if(!stopping&&!Harnet::parseAction(text,action)) {
    Serial.println("Commands: go, ruka, leg_fr, leg_rr, leg_rl, left, right, stop (signals off).");return;
  }
  if(xSemaphoreTake(controlMutex,pdMS_TO_TICKS(50))!=pdTRUE) {
    Serial.println("Controller busy. No command queued.");return;
  }
  Harnet::Result result=Harnet::Result::Ok;
  if(stopping)controller.stop("serial_stop");
  else result=controller.serial(action,millis());
  xSemaphoreGive(controlMutex);
  Serial.print("OTH ");Serial.print(text);Serial.print(": ");Serial.println(Harnet::resultName(result));
}
void readSerial() {
  while(Serial.available()) {
    const char c=static_cast<char>(Serial.read());
    if(c=='\r'||c=='\n') {
      if(serialLength||serialOverflow)handleSerialLine();
      serialLength=0;serialOverflow=false;
    } else if(serialLength<sizeof(serialLine)-1&&!serialOverflow)serialLine[serialLength++]=c;
    else serialOverflow=true;
  }
}
void logMotionStatus() {
  if(!controllerReady||xSemaphoreTake(controlMutex,pdMS_TO_TICKS(5))!=pdTRUE)return;
  const Harnet::Snapshot status=controller.snapshot();
  xSemaphoreGive(controlMutex);
  if(status.busy&&(!loggedBusy||loggedPhase!=status.phaseIndex||loggedAction!=status.action)) {
    Serial.printf("OTH %s | %u/%u %s: ",Harnet::actionName(status.action),
      status.phaseIndex,status.phaseCount,Harnet::phaseName(status.phase));
    Serial.println(Harnet::phaseExpected(status.phase,status.action));
  } else if(loggedBusy&&!status.busy) {
    Serial.println(status.fault?"OTH: hardware error":
      status.frame.active?Harnet::actionExpected(status.lastAction):"OTH: signals off");
  }
  loggedBusy=status.busy;loggedPhase=status.phaseIndex;loggedAction=status.action;
}
void setup() {
  Serial.begin(115200);
  Serial.println("HARNET OTH v3: go / ruka / left / right. Outputs OFF until a command.");
  controlMutex=xSemaphoreCreateMutex();
  if(!controlMutex||!output.begin()){output.disable();Serial.println("Output initialization failed.");return;}
  bootId=esp_random();if(!bootId)bootId=1;
  controller.begin(esp_random(),millis());
  if(xTaskCreatePinnedToCore(controlTask,"legacy_motion",4096,nullptr,2,nullptr,1)!=pdPASS) {
    output.disable();Serial.println("Control task failed.");return;
  }
  controllerReady=true;
  Serial.println("Commands: go, ruka, leg_fr, leg_rr, leg_rl, left, right, stop. Serial 115200 baud, Newline.");
  Serial.println("Starting Wi-Fi. Flash Mode DIO / Flash Frequency 40MHz.");
  WiFi.mode(WIFI_AP);
  const IPAddress ip(192,168,4,1);
  if(!WiFi.softAPConfig(ip,ip,IPAddress(255,255,255,0))||
     !WiFi.softAP(Config::kWifiName,Config::kWifiPassword)) {
    Serial.println("Wi-Fi setup failed. Serial commands are still available.");return;
  }
  server.on("/",HTTP_GET,[]{noCache();server.send_P(200,"text/html; charset=utf-8",WEB_INDEX);});
  server.on("/style.css",HTTP_GET,[]{noCache();server.send_P(200,"text/css; charset=utf-8",WEB_STYLE);});
  server.on("/app.js",HTTP_GET,[]{noCache();server.send_P(200,"application/javascript; charset=utf-8",WEB_APP);});
  server.on("/api/status",HTTP_GET,sendStatus);
  server.on("/api/connect",HTTP_POST,connectControl);
  server.on("/api/heartbeat",HTTP_POST,heartbeat);
  server.on("/api/command",HTTP_POST,command);
  server.on("/api/stop",HTTP_POST,stopAll);
  server.onNotFound([]{sendError(404,"not_found");});
  server.begin();networkReady=true;
  Serial.print("Wi-Fi: ");Serial.println(Config::kWifiName);
  Serial.print("Open http://");Serial.println(WiFi.softAPIP());
}
void loop(){if(networkReady)server.handleClient();readSerial();logMotionStatus();delay(1);}
