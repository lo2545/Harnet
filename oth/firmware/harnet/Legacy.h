#pragma once
#include "Config.h"

namespace Harnet {
enum class Action { None, Step, Leg, Left, Right, LegFR, LegRR, LegRL };
bool isLeg(Action action);
bool isContinuous(Action action);
enum class Owner { None, Web, Serial };
enum class Result { Ok, Busy, NoSession, StaleCommand, InvalidAction, HardwareError };
enum class Phase : uint8_t {
  None, PrepareFront, PrepareRear, LiftRL, SwingRL, PlantRL,
  LiftFR, SwingFR, PlantFR, BodyFirst, LiftRR, SwingRR, PlantRR,
  LiftFL, SwingFL, PlantFL, BodySecond, LegBalance, LegRaise
};
struct Frame {
  uint8_t percent[Config::kServoCount] = {};
  uint16_t active = 0;
};
class Output {
 public:
  virtual bool apply(const Frame& frame) = 0;
  virtual void disable() = 0;
  virtual ~Output() = default;
};
bool validFrame(const Frame& frame);
bool parseAction(const char* text,Action& action);
bool parseNumber(const char* text,uint32_t& out);
const char* actionName(Action action);
const char* phaseName(Phase phase);
const char* phaseExpected(Phase phase,Action action);
const char* actionExpected(Action action);
const char* ownerName(Owner owner);
const char* resultName(Result result);
class LegacyMotion {
 public:
  explicit LegacyMotion(Output& output):output_(output) {}
  void begin();
  Result start(Action action,uint32_t now);
  void tick(uint32_t now);
  void stop();
  bool busy() const { return busy_; }
  bool fault() const { return fault_; }
  bool initialized() const { return frame_.active==Config::kAllServos; }
  Action action() const { return action_; }
  Action lastAction() const { return lastAction_; }
  Phase phase() const { return phase_; }
  uint8_t phaseIndex() const { return phaseIndex_; }
  uint8_t phaseCount() const { return phaseCount_; }
  uint32_t elapsedMs() const;
  uint32_t durationMs() const { return durationMs_; }
  uint8_t cursor() const { return cursor_; }
  uint8_t count() const { return count_; }
  const Frame& frame() const { return frame_; }
 private:
  struct Event { int8_t servo; uint8_t percent; uint16_t afterMs; Phase phase; uint8_t stage; };
  static constexpr uint8_t kMaxEvents=80;
  Output& output_;
  Event events_[kMaxEvents];
  Frame frame_;
  uint8_t cursor_=0,count_=0,phaseIndex_=0,phaseCount_=0;
  uint32_t lastEvent_=0,observedNow_=0,completedMs_=0,durationMs_=0;
  uint16_t wait_=0;
  bool busy_=false,fault_=false,planError_=false;
  Action action_=Action::None,lastAction_=Action::None,building_=Action::None;
  Phase phase_=Phase::None;
  void add(int8_t servo,uint8_t percent,uint16_t afterMs,Phase phase);
  void defaults();
  void step();
  void leg();
  void turn();
  void plan(Action action, bool prepare);
};
struct Snapshot {
  uint32_t revision;
  Owner owner;
  bool busy,fault;
  Action action,lastAction;
  Phase phase;
  uint8_t phaseIndex,phaseCount;
  uint32_t elapsedMs,durationMs;
  uint8_t cursor,count;
  const char* reason;
  Frame frame;
};
class Controller {
 public:
  explicit Controller(Output& output):motion_(output) {}
  void begin(uint32_t seed,uint32_t now);
  void tick(uint32_t now);
  Result connect(uint32_t client,uint32_t now);
  Result heartbeat(uint32_t session,uint32_t now);
  Result command(uint32_t session,uint32_t seq,Action action,uint32_t now);
  Result serial(Action action,uint32_t now);
  void stop(const char* reason="operator");
  Snapshot snapshot() const;
  uint32_t session() const { return session_; }
  uint32_t sequence() const { return sequence_; }
 private:
  LegacyMotion motion_;
  Owner owner_=Owner::None;
  uint32_t session_=0,client_=0,nextSession_=1,sequence_=0,lastSeen_=0,revision_=0;
  const char* reason_="startup";
  void hardwareFailure();
};
}
