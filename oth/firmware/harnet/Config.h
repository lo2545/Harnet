#pragma once
#include <stdint.h>

namespace Config {
constexpr char kWifiName[] = "HARNET";
constexpr char kWifiPassword[] = "harnet2026";
constexpr uint8_t kServoCount = 12;
constexpr uint16_t kAllServos = 0x0fff;
constexpr uint32_t kLinkTimeoutMs = 1500;
constexpr uint32_t kTickMs = 10;
// Faster, distinct phases. PWM frequency and joint angle endpoints stay unchanged.
constexpr uint16_t kPrepareFrontMs = 500;
constexpr uint16_t kPrepareRearMs = 200;
constexpr uint16_t kLiftMs = 220;
constexpr uint16_t kSwingMs = 220;
constexpr uint16_t kPlantMs = 300;
constexpr uint16_t kBodyShiftMs = 300;
constexpr uint16_t kLegBalanceMs = 250;
constexpr uint16_t kLegSettleMs = 600;
// Preposition each lifted leg, then rotate all four planted base joints together.
constexpr uint8_t kTurnYawPercent = 35;
constexpr uint16_t kTurnPushMs = 450;
constexpr bool kSwapTurnDirections = false;
static_assert(kTurnYawPercent > 0 && kTurnYawPercent <= 50, "Turn yaw");
constexpr uint8_t kPins[12] = {13,14,27,4,16,17,5,18,19,26,25,33};
// Original ServoWrap endpoints from old/arkadiy-core-master/arkadiy_core.ino.
// These are historical settings, not measured mechanical limits.
constexpr uint8_t kAngleAtZero[12] = {0,0,175,180,165,0,0,0,172,180,180,20};
constexpr uint8_t kAngleAtHundred[12] = {100,85,0,80,80,180,100,100,0,80,80,180};
constexpr uint16_t angle(uint8_t servo,uint8_t percent) {
  return kAngleAtZero[servo] +
    (static_cast<int32_t>(kAngleAtHundred[servo])-kAngleAtZero[servo])*percent/100;
}
constexpr uint16_t pulse(uint8_t servo,uint8_t percent) {
  return 544UL+angle(servo,percent)*1856UL/180UL;
}
}
