#pragma once
#include "Legacy.h"
#include <Arduino.h>
#include <driver/gpio.h>
#include <driver/ledc.h>
#include <soc/soc_caps.h>

#if !SOC_LEDC_SUPPORT_HS_MODE
#error "HARNET oth requires classic ESP32 (ESP32 Dev Module), with two LEDC groups."
#endif

class ServoOutput final : public Harnet::Output {
 public:
  bool begin() {
    disable();
    for (uint8_t group = 0; group < 2; ++group) {
      ledc_timer_config_t timer = {};
      timer.speed_mode = group == 0 ? LEDC_LOW_SPEED_MODE : LEDC_HIGH_SPEED_MODE;
      timer.duty_resolution = LEDC_TIMER_16_BIT;
      timer.timer_num = LEDC_TIMER_0;
      timer.freq_hz = 50;
      timer.clk_cfg = LEDC_AUTO_CLK;
      if (ledc_timer_config(&timer) != ESP_OK) { disable(); return false; }
    }
    return true;
  }
  bool apply(const Harnet::Frame& frame) override {
    // Validate all joints before touching the first channel.
    if (!Harnet::validFrame(frame)) return false;
    uint32_t duties[Config::kServoCount];
    for (uint8_t i = 0; i < Config::kServoCount; ++i) {
      const uint16_t pulse = Config::pulse(i, frame.percent[i]);
      if (pulse < 544 || pulse > 2400) return false;
      duties[i] = (static_cast<uint32_t>(pulse) * 65536UL + 10000UL) / 20000UL;
    }
    // Controller calls are serialized by controlMutex. Plain duty updates
    // preserve the configured hpoint and do not require the fade service.
    for (uint8_t i = 0; i < Config::kServoCount; ++i) {
      if (!(frame.active & (1U << i))) {
        disableChannel(i);
        continue;
      }
      const ledc_mode_t mode = i < 8 ? LEDC_LOW_SPEED_MODE : LEDC_HIGH_SPEED_MODE;
      const ledc_channel_t channelId = static_cast<ledc_channel_t>(i % 8);
      if (!attached_[i]) {
        ledc_channel_config_t channel = {};
        channel.gpio_num = Config::kPins[i];
        channel.speed_mode = mode;
        channel.channel = channelId;
        channel.timer_sel = LEDC_TIMER_0;
        channel.duty = duties[i];
        channel.hpoint = 0;
        // Mark before configuration so rollback also stops a partially configured channel.
        attached_[i] = true;
        if (ledc_channel_config(&channel) != ESP_OK) { disable(); return false; }
      } else if (ledc_set_duty(mode, channelId, duties[i]) != ESP_OK ||
                 ledc_update_duty(mode, channelId) != ESP_OK) {
        disable(); return false;
      }
    }
    return true;
  }
  void disable() override {
    for (uint8_t i = 0; i < Config::kServoCount; ++i) {
      disableChannel(i);
    }
  }
 private:
  void disableChannel(uint8_t i) {
    if (attached_[i]) {
      ledc_stop(i < 8 ? LEDC_LOW_SPEED_MODE : LEDC_HIGH_SPEED_MODE,
                static_cast<ledc_channel_t>(i % 8), 0);
      attached_[i] = false;
    }
    const gpio_num_t pin = static_cast<gpio_num_t>(Config::kPins[i]);
    gpio_reset_pin(pin); gpio_set_level(pin, 0); gpio_set_direction(pin, GPIO_MODE_OUTPUT);
  }
  bool attached_[Config::kServoCount] = {};
};
