#pragma once

#include <vector>
#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include "esphome/components/uart/uart.h"

#ifdef USE_SENSOR
#include "esphome/components/sensor/sensor.h"
#endif

namespace esphome {
namespace ld6001a {

static const uint8_t MAX_TARGETS = 3;

struct Target {
  uint32_t id{0};
  float x{NAN};
  float y{NAN};
  float z{NAN};
};

// Минимальный компонент для HLK-LD6001A: только demo-режим протокола
// (AT+DEBUG=3), только X/Y/Z до MAX_TARGETS целей. Без зон, без runtime
// number-конфига, без on_target_enter/left — этого достаточно для fusion-логики
// на уровне YAML (см. motion-template.yaml).
class LD6001AComponent : public Component, public uart::UARTDevice {
 public:
  void setup() override;
  void dump_config() override;
  void loop() override;
  float get_setup_priority() const override { return setup_priority::AFTER_WIFI; }

  void set_throttle(uint32_t ms) { this->throttle_ = ms; }
  void set_reset_pin(InternalGPIOPin *pin) { this->reset_pin_ = pin; }
  void set_ground_radius_cm(uint16_t cm) { this->ground_radius_cm_ = cm; }
  void set_installation_height_cm(uint16_t cm) { this->installation_height_cm_ = cm; }

#ifdef USE_SENSOR
  void set_target_count_sensor(sensor::Sensor *s) { this->target_count_sensor_ = s; }
  void set_target_x_sensor(uint8_t i, sensor::Sensor *s) { this->target_x_sensors_[i] = s; }
  void set_target_y_sensor(uint8_t i, sensor::Sensor *s) { this->target_y_sensors_[i] = s; }
  void set_target_z_sensor(uint8_t i, sensor::Sensor *s) { this->target_z_sensors_[i] = s; }
#endif

 protected:
  void handle_byte_(uint8_t byte);
  void handle_frame_();
  void publish_();

  InternalGPIOPin *reset_pin_{nullptr};
  uint32_t throttle_{200};
  uint16_t ground_radius_cm_{600};
  uint16_t installation_height_cm_{270};

  // сборка кадра
  static const uint8_t HEADER_LEN = 8;
  uint8_t header_match_{0};
  bool in_frame_{false};
  uint32_t expected_len_{0};
  std::vector<uint8_t> buffer_;

  Target targets_[MAX_TARGETS];
  uint8_t target_count_{0};
  uint32_t last_publish_{0};

#ifdef USE_SENSOR
  sensor::Sensor *target_count_sensor_{nullptr};
  sensor::Sensor *target_x_sensors_[MAX_TARGETS]{};
  sensor::Sensor *target_y_sensors_[MAX_TARGETS]{};
  sensor::Sensor *target_z_sensors_[MAX_TARGETS]{};
#endif
};

}  // namespace ld6001a
}  // namespace esphome
