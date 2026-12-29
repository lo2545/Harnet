#include "Legacy.h"

namespace Harnet {
bool isLeg(Action a) { return a==Action::Leg||a==Action::LegFR||a==Action::LegRR||a==Action::LegRL; }
bool isContinuous(Action a) { return a==Action::Step||a==Action::Left||a==Action::Right; }
static bool same(const char* a,const char* b) {
  if(!a||!b)return false;
  while(*a&&*a==*b){++a;++b;}return *a==*b;
}
bool validFrame(const Frame& frame) {
  if(frame.active&~Config::kAllServos)return false;
  for(uint8_t i=0;i<Config::kServoCount;++i)if(frame.percent[i]>100)return false;
  return true;
}
bool parseAction(const char* text,Action& action) {
  if(same(text,"go"))action=Action::Step;
  else if(same(text,"ruka"))action=Action::Leg;
  else if(same(text,"left"))action=Action::Left;
  else if(same(text,"right"))action=Action::Right;
  else if(same(text,"leg_fr"))action=Action::LegFR;
  else if(same(text,"leg_rr"))action=Action::LegRR;
  else if(same(text,"leg_rl"))action=Action::LegRL;
  else return false;
  return true;
}
bool parseNumber(const char* text,uint32_t& out) {
  if(!text||!*text)return false;
  uint32_t value=0;
  for(const char* p=text;*p;++p) {
    if(*p<'0'||*p>'9')return false;
    const uint32_t digit=static_cast<uint32_t>(*p-'0');
    if(value>(UINT32_MAX-digit)/10)return false;
    value=value*10+digit;
  }
  out=value;return true;
}
const char* actionName(Action action) {
  switch(action) {
    case Action::Step:return "go";
    case Action::Leg:return "ruka";
    case Action::Left:return "left";
    case Action::Right:return "right";
    case Action::LegFR:return "leg_fr";
    case Action::LegRR:return "leg_rr";
    case Action::LegRL:return "leg_rl";
    default:return "none";
  }
}
const char* phaseName(Phase phase) {
  static const char* const names[]={"none","prepare_front","prepare_rear",
    "lift_rl","swing_rl","plant_rl","lift_fr","swing_fr","plant_fr","body_first",
    "lift_rr","swing_rr","plant_rr","lift_fl","swing_fl","plant_fl","body_second",
    "leg_balance","leg_raise"};
  const uint8_t id=static_cast<uint8_t>(phase);
  return id<=static_cast<uint8_t>(Phase::LegRaise)?names[id]:"none";
}
const char* ownerName(Owner owner) {
  return owner==Owner::Web?"web":owner==Owner::Serial?"serial":"none";
}
const char* actionExpected(Action action) {
  if(isLeg(action))return "Выбранная лапа должна остаться поднятой. Следующая команда сначала вернёт все лапы в стойку.";
  switch(action) {
    case Action::Step:return "Цикл завершён. Робот должен сместиться вперёд и удерживать позу.";
    case Action::Leg:return "Команда завершена. Передняя левая лапа должна остаться поднятой. Повторный запуск сначала опустит её.";
    case Action::Left:return "Цикл завершён. Ожидается небольшой разворот влево; точный угол не задаётся.";
    case Action::Right:return "Цикл завершён. Ожидается небольшой разворот вправо; точный угол не задаётся.";
    default:return "Выбери команду. Подключение управления не запускает движение.";
  }
}
const char* phaseExpected(Phase phase,Action action) {
  const bool turning=action==Action::Left||action==Action::Right;
  if(phase==Phase::LegBalance&&isLeg(action))return "Опорная лапа меняет положение у основания; выбранная лапа ещё опущена.";
  if(phase==Phase::LegRaise&&isLeg(action)) {
    switch(action) {
      case Action::LegFR:return "Поднимается передняя правая лапа; остальные три удерживают опору.";
      case Action::LegRR:return "Поднимается задняя правая лапа; остальные три удерживают опору.";
      case Action::LegRL:return "Поднимается задняя левая лапа; остальные три удерживают опору.";
      default:return "Поднимается передняя левая лапа; остальные три удерживают опору.";
    }
  }
  if(turning&&(phase==Phase::SwingRL||phase==Phase::SwingFR||phase==Phase::SwingRR||phase==Phase::SwingFL))
    return "Поднятая лапа поворачивается у основания для следующего разворота корпуса; остальные удерживают опору.";
  switch(phase) {
    case Phase::PrepareFront:return "Передние лапы возвращаются в исходную позу. Если левая была поднята, она сначала опускается.";
    case Phase::PrepareRear:return "Задние лапы принимают исходную позу; все четыре лапы должны быть готовы к движению.";
    case Phase::LiftRL:return "Поднимается задняя левая лапа. Остальные лапы удерживают опору.";
    case Phase::LiftFR:return "Поднимается передняя правая лапа. Остальные лапы удерживают опору.";
    case Phase::LiftRR:return "Поднимается задняя правая лапа. Остальные лапы удерживают опору.";
    case Phase::LiftFL:return "Поднимается передняя левая лапа. Остальные лапы удерживают опору.";
    case Phase::SwingRL:return action==Action::Left?"Задняя левая лапа переносится назад для разворота влево.":"Задняя левая лапа переносится вперёд.";
    case Phase::SwingFR:return action==Action::Right?"Передняя правая лапа переносится назад для разворота вправо.":"Передняя правая лапа переносится вперёд.";
    case Phase::SwingRR:return action==Action::Right?"Задняя правая лапа переносится назад для разворота вправо.":"Задняя правая лапа переносится вперёд.";
    case Phase::SwingFL:return action==Action::Left?"Передняя левая лапа переносится назад для разворота влево.":"Передняя левая лапа переносится вперёд.";
    case Phase::PlantRL:return "Задняя левая лапа опускается и принимает опору.";
    case Phase::PlantFR:return "Передняя правая лапа опускается и принимает опору.";
    case Phase::PlantRR:return "Задняя правая лапа опускается и принимает опору.";
    case Phase::PlantFL:return "Передняя левая лапа опускается и принимает опору.";
    case Phase::BodyFirst:return turning?"Корпус должен начать разворот: левая и правая стороны работают в противоположных направлениях.":"Корпус продвигается вперёд после перестановки задней левой и передней правой лап.";
    case Phase::BodySecond:return turning?"Все четыре лапы на опоре. Основания одновременно возвращаются в середину и разворачивают корпус; затем цикл повторяется.":"Корпус завершает перемещение вперёд; затем цикл повторяется до остановки.";
    case Phase::LegBalance:return "Передняя правая лапа меняет положение у основания; передняя левая ещё опущена.";
    case Phase::LegRaise:return "Передняя левая лапа поднимается. Ждём окончания движения; после команды она останется поднятой.";
    default:return "Движений нет.";
  }
}
const char* resultName(Result result) {
  switch(result) {
    case Result::Ok:return "ok";
    case Result::Busy:return "busy";
    case Result::NoSession:return "session_expired";
    case Result::StaleCommand:return "stale_command";
    case Result::InvalidAction:return "invalid_action";
    default:return "hardware_error";
  }
}
void LegacyMotion::begin() {
  output_.disable();frame_=Frame();cursor_=count_=phaseIndex_=phaseCount_=0;
  wait_=0;lastEvent_=observedNow_=completedMs_=durationMs_=0;
  busy_=fault_=planError_=false;
  action_=lastAction_=building_=Action::None;phase_=Phase::None;
}
void LegacyMotion::add(int8_t servo,uint8_t percent,uint16_t afterMs,Phase phase) {
  if(count_>=kMaxEvents||servo>=Config::kServoCount||servo< -1||percent>100) {
    planError_=true;return;
  }
  if(!count_||events_[count_-1].phase!=phase)++phaseCount_;
  events_[count_++]={servo,percent,afterMs,phase,phaseCount_};
  durationMs_+=afterMs;
}
void LegacyMotion::defaults() {
  for(uint8_t base=0;base<6;base+=3) {
    add(base,50,0,Phase::PrepareFront);
    add(base+1,70,0,Phase::PrepareFront);
    add(base+2,0,base==3?Config::kPrepareFrontMs:0,Phase::PrepareFront);
  }
  for(uint8_t base=6;base<12;base+=3) {
    add(base,50,0,Phase::PrepareRear);
    add(base+1,70,0,Phase::PrepareRear);
    add(base+2,0,base==9?Config::kPrepareRearMs:0,Phase::PrepareRear);
  }
}
void LegacyMotion::step() {
  // Retain the proven forward targets and leg order; shorten only the dwell times.
  add(10,100,Config::kLiftMs,Phase::LiftRL);
  add(9,100,Config::kSwingMs,Phase::SwingRL);
  add(10,70,Config::kPlantMs,Phase::PlantRL);
  add(1,100,Config::kLiftMs,Phase::LiftFR);
  add(0,20,Config::kSwingMs,Phase::SwingFR);
  add(1,70,Config::kPlantMs,Phase::PlantFR);
  for(uint8_t offset=0;offset<60;offset+=5) {
    add(0,20+offset,0,Phase::BodyFirst);add(9,100-offset,0,Phase::BodyFirst);
  }
  add(-1,0,Config::kBodyShiftMs,Phase::BodyFirst);
  add(7,100,Config::kLiftMs,Phase::LiftRR);
  add(6,100,Config::kSwingMs,Phase::SwingRR);
  add(7,70,Config::kPlantMs,Phase::PlantRR);
  add(4,100,Config::kLiftMs,Phase::LiftFL);
  add(3,20,Config::kSwingMs,Phase::SwingFL);
  add(4,70,Config::kPlantMs,Phase::PlantFL);
  for(uint8_t offset=0;offset<60;offset+=5) {
    add(3,20+offset,0,Phase::BodySecond);add(6,100-offset,0,Phase::BodySecond);
  }
  add(-1,0,Config::kBodyShiftMs,Phase::BodySecond);
}
void LegacyMotion::leg() {
  const uint8_t base=building_==Action::LegFR?0:building_==Action::LegRR?6:building_==Action::LegRL?9:3;
  const bool right=base==0||base==6;
  const uint8_t support=base==0?3:base==3?0:base==6?9:6;
  add(support,right?100:0,Config::kLegBalanceMs,Phase::LegBalance);
  add(base,right?85:15,0,Phase::LegRaise);add(base+1,80,0,Phase::LegRaise);
  // Stay busy while the physical leg travels; the previous version completed immediately.
  add(base+2,70,Config::kLegSettleMs,Phase::LegRaise);
}
void LegacyMotion::turn() {
  const uint8_t bases[]={9,0,6,3};
  const Phase lifts[]={Phase::LiftRL,Phase::LiftFR,Phase::LiftRR,Phase::LiftFL};
  const Phase swings[]={Phase::SwingRL,Phase::SwingFR,Phase::SwingRR,Phase::SwingFL};
  const Phase plants[]={Phase::PlantRL,Phase::PlantFR,Phase::PlantRR,Phase::PlantFL};
  const bool left=(building_==Action::Left)!=Config::kSwapTurnDirections;
  for(uint8_t i=0;i<4;++i) {
    const uint8_t b=bases[i];
    // Mirrored servo endpoints: equal physical yaw requires opposite percentages.
    const bool positive=(b==0||b==6)==left;
    add(b+1,100,Config::kLiftMs,lifts[i]);
    add(b,positive?50+Config::kTurnYawPercent:50-Config::kTurnYawPercent,Config::kSwingMs,swings[i]);
    add(b+1,70,Config::kPlantMs,plants[i]);
  }
  for(uint8_t b=0;b<12;b+=3)add(b,50,0,Phase::BodySecond);
  add(-1,0,Config::kTurnPushMs,Phase::BodySecond);
}
void LegacyMotion::plan(Action action,bool prepare) {
  count_=cursor_=phaseIndex_=phaseCount_=0;planError_=false;wait_=0;
  completedMs_=durationMs_=0;phase_=Phase::None;building_=action;
  if(prepare)defaults();
  if(isLeg(action))leg();else if(action==Action::Step)step();else turn();
}
Result LegacyMotion::start(Action action,uint32_t now) {
  if(fault_)return Result::HardwareError;
  if(busy_)return Result::Busy;
  if(!isContinuous(action)&&!isLeg(action))
    return Result::InvalidAction;
  lastEvent_=observedNow_=now;
  // Always lower a previously raised paw before replaying the same gesture.
  plan(action,true);
  if(planError_||!count_)return Result::InvalidAction;
  action_=lastAction_=action;busy_=true;tick(now);
  return fault_?Result::HardwareError:Result::Ok;
}
uint32_t LegacyMotion::elapsedMs() const {
  if(!busy_)return lastAction_==Action::None?0:durationMs_;
  uint32_t current=static_cast<uint32_t>(observedNow_-lastEvent_);
  if(current>wait_)current=wait_;
  return completedMs_+current;
}
void LegacyMotion::tick(uint32_t now) {
  observedNow_=now;
  if(!busy_||fault_)return;
  if(static_cast<uint32_t>(now-lastEvent_)<wait_)return;
  completedMs_+=wait_;lastEvent_=now;wait_=0;
  bool changed=false;
  for(uint8_t budget=0;budget<=kMaxEvents;++budget) {
    if(cursor_>=count_) {
      if(isContinuous(action_))plan(action_,false);
      else {busy_=false;action_=Action::None;break;}
    }
    const Event event=events_[cursor_++];
    phase_=event.phase;phaseIndex_=event.stage;
    if(event.servo>=0) {
      frame_.percent[event.servo]=event.percent;
      frame_.active|=static_cast<uint16_t>(1U<<event.servo);
      changed=true;
    }
    wait_=event.afterMs;
    if(wait_)break;
  }
  if(changed&&(!validFrame(frame_)||!output_.apply(frame_))) {
    output_.disable();frame_.active=0;busy_=false;fault_=true;action_=Action::None;
  }
}
void LegacyMotion::stop() {
  output_.disable();frame_.active=0;busy_=false;
  action_=lastAction_=building_=Action::None;phase_=Phase::None;
  cursor_=count_=phaseIndex_=phaseCount_=0;wait_=0;
  completedMs_=durationMs_=0;
}
void Controller::begin(uint32_t seed,uint32_t now) {
  motion_.begin();owner_=Owner::None;session_=client_=sequence_=revision_=0;
  nextSession_=seed?seed:1;lastSeen_=now;reason_="startup";
}
void Controller::hardwareFailure() {
  motion_.stop();owner_=Owner::None;session_=client_=sequence_=0;reason_="hardware_error";++revision_;
}
void Controller::tick(uint32_t now) {
  if(owner_==Owner::Web&&session_&&static_cast<uint32_t>(now-lastSeen_)>=Config::kLinkTimeoutMs) {
    stop("link_lost");return;
  }
  const bool wasBusy=motion_.busy();
  const uint8_t before=motion_.cursor();
  motion_.tick(now);
  if(motion_.fault()){if(owner_!=Owner::None)hardwareFailure();return;}
  if(before!=motion_.cursor()||wasBusy!=motion_.busy())++revision_;
  if(wasBusy&&!motion_.busy())reason_="complete";
}
Result Controller::connect(uint32_t client,uint32_t now) {
  tick(now);
  if(motion_.fault())return Result::HardwareError;
  if(!client)return Result::NoSession;
  if(owner_==Owner::Serial)return Result::Busy;
  if(session_)return client_==client?Result::Ok:Result::Busy;
  owner_=Owner::Web;session_=nextSession_++;if(!nextSession_)nextSession_=1;
  client_=client;sequence_=0;lastSeen_=now;reason_="connected";++revision_;return Result::Ok;
}
Result Controller::heartbeat(uint32_t session,uint32_t now) {
  tick(now);
  if(!session_||session!=session_)return Result::NoSession;
  lastSeen_=now;return Result::Ok;
}
Result Controller::command(uint32_t session,uint32_t seq,Action action,uint32_t now) {
  tick(now);
  if(!session_||session!=session_)return Result::NoSession;
  if(!seq||seq<=sequence_)return Result::StaleCommand;
  sequence_=seq;lastSeen_=now;
  const Result result=motion_.start(action,now);
  if(result==Result::HardwareError){hardwareFailure();return result;}
  if(result==Result::Ok){reason_="running";++revision_;}
  return result;
}
Result Controller::serial(Action action,uint32_t now) {
  tick(now);
  if(owner_==Owner::Web)return Result::Busy;
  const Result result=motion_.start(action,now);
  if(result==Result::HardwareError){hardwareFailure();return result;}
  if(result==Result::Ok){owner_=Owner::Serial;reason_="running";++revision_;}
  return result;
}
void Controller::stop(const char* reason) {
  motion_.stop();owner_=Owner::None;session_=client_=sequence_=0;reason_=reason;++revision_;
}
Snapshot Controller::snapshot() const {
  return {revision_,owner_,motion_.busy(),motion_.fault(),motion_.action(),
    motion_.lastAction(),motion_.phase(),motion_.phaseIndex(),motion_.phaseCount(),
    motion_.elapsedMs(),motion_.durationMs(),motion_.cursor(),motion_.count(),reason_,motion_.frame()};
}
}
