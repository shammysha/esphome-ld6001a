#include "ld6001a.h"
#include "esphome/core/log.h"
#include <cstring>

namespace esphome {
namespace ld6001a {

static const char *const TAG = "ld6001a";
static const uint8_t FRAME_HEADER[8] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};
// F(4, reserved) + ID(4) + X(4) + Y(4) + Z(4) + Vx(4) + Vy(4) + Vz(4)
static const size_t PERSON_RECORD_SIZE = 32;

void LD6001AComponent::setup() {
  ESP_LOGCONFIG(TAG, "Setting up HLK-LD6001A...");

  if (this->reset_pin_ != nullptr) {
    this->reset_pin_->pin_mode(gpio::FLAG_OUTPUT);
    // NRST активен по низкому уровню на большинстве Hi-Link 60G модулей — держим
    // высокий уровень, т.е. модуль вне сброса
    this->reset_pin_->digital_write(true);
  }

  char cmd[48];
  snprintf(cmd, sizeof(cmd), "AT+RANGE=%u\n", (unsigned) this->ground_radius_cm_);
  this->write_str(cmd);
  delay(50);
  snprintf(cmd, sizeof(cmd), "AT+HEIGHTD=%u\n", (unsigned) this->installation_height_cm_);
  this->write_str(cmd);
  delay(50);
  // Подробный режим протокола — только в нём модуль отдаёт X/Y/Z (в простом
  // режиме, DEBUG=0, кадр содержит только число целей)
  this->write_str("AT+DEBUG=3\n");
}

void LD6001AComponent::dump_config() {
  ESP_LOGCONFIG(TAG, "HLK-LD6001A radar (minimal component, %d targets max)", MAX_TARGETS);
  ESP_LOGCONFIG(TAG, "  Ground radius: %u cm", (unsigned) this->ground_radius_cm_);
  ESP_LOGCONFIG(TAG, "  Installation height: %u cm", (unsigned) this->installation_height_cm_);
}

void LD6001AComponent::loop() {
  while (this->available()) {
    uint8_t byte;
    if (this->read_byte(&byte)) {
      this->handle_byte_(byte);
    }
  }

  uint32_t now = millis();
  if (now - this->last_publish_ >= this->throttle_) {
    this->last_publish_ = now;
    this->publish_();
  }
}

void LD6001AComponent::handle_byte_(uint8_t byte) {
  if (!this->in_frame_) {
    if (byte == FRAME_HEADER[this->header_match_]) {
      this->header_match_++;
      if (this->header_match_ == HEADER_LEN) {
        this->in_frame_ = true;
        this->header_match_ = 0;
        this->buffer_.clear();
        this->expected_len_ = 0;
      }
    } else {
      // возможно, это начало нового совпадения (например, после байта 0x00 идёт 0x01)
      this->header_match_ = (byte == FRAME_HEADER[0]) ? 1 : 0;
    }
    return;
  }

  this->buffer_.push_back(byte);

  // первые 4 накопленных байта после HEAD — это поле LENGTH. По протоколу оно
  // считает всё включая сам HEAD и себя, но БЕЗ финального 1-байтового CHECK —
  // проверено на примере из мануала Hi-Link (64 = 8 HEAD + 4*6 конверт + 32 person).
  // Значит после HEAD нужно собрать ровно LENGTH-8 байт конверта+данных плюс 1 байт CHECK.
  if (this->buffer_.size() == 4) {
    uint32_t length;
    memcpy(&length, this->buffer_.data(), 4);

    if (length < HEADER_LEN + 4 || length > 4096) {
      ESP_LOGW(TAG, "Bogus frame length %u, resyncing", (unsigned) length);
      this->in_frame_ = false;
      this->buffer_.clear();
      return;
    }
    this->expected_len_ = (length - HEADER_LEN) + 1;  // +1 = завершающий CHECK-байт
  }

  if (this->expected_len_ != 0 && this->buffer_.size() == this->expected_len_) {
    this->handle_frame_();
    this->in_frame_ = false;
    this->buffer_.clear();
  }
}

void LD6001AComponent::handle_frame_() {
  // buffer_ (после LENGTH, который уже прочитан выше) содержит:
  //   FRAME(4) TLV=1(4) POINTLENGTH(4) TLV=2(4) TRACKLENGTH(4) [люди...] CHECK(1)
  // т.е. индексы внутри buffer_: [0..3]=LENGTH [4..7]=FRAME [8..11]=TLV1
  // [12..15]=POINTLENGTH [16..19]=TLV2 [20..23]=TRACKLENGTH [24..]=данные
  if (this->buffer_.size() < 24) {
    ESP_LOGW(TAG, "Frame too short: %u bytes", (unsigned) this->buffer_.size());
    return;
  }

  uint32_t point_length, track_length;
  memcpy(&point_length, &this->buffer_[12], 4);
  memcpy(&track_length, &this->buffer_[20], 4);

  size_t offset = 24 + point_length;
  uint8_t count = track_length / PERSON_RECORD_SIZE;
  if (count > MAX_TARGETS) {
    count = MAX_TARGETS;
  }

  for (uint8_t i = 0; i < MAX_TARGETS; i++) {
    if (i < count && offset + PERSON_RECORD_SIZE <= this->buffer_.size()) {
      Target t;
      memcpy(&t.id, &this->buffer_[offset + 4], 4);
      memcpy(&t.x, &this->buffer_[offset + 8], 4);
      memcpy(&t.y, &this->buffer_[offset + 12], 4);
      memcpy(&t.z, &this->buffer_[offset + 16], 4);
      this->targets_[i] = t;
      offset += PERSON_RECORD_SIZE;
    } else {
      this->targets_[i] = Target{};
    }
  }
  this->target_count_ = count;
}

void LD6001AComponent::publish_() {
#ifdef USE_SENSOR
  if (this->target_count_sensor_ != nullptr) {
    this->target_count_sensor_->publish_state(this->target_count_);
  }
  for (uint8_t i = 0; i < MAX_TARGETS; i++) {
    if (this->target_x_sensors_[i] != nullptr) {
      this->target_x_sensors_[i]->publish_state(this->targets_[i].x);
    }
    if (this->target_y_sensors_[i] != nullptr) {
      this->target_y_sensors_[i]->publish_state(this->targets_[i].y);
    }
    if (this->target_z_sensors_[i] != nullptr) {
      this->target_z_sensors_[i]->publish_state(this->targets_[i].z);
    }
  }
#endif
}

}  // namespace ld6001a
}  // namespace esphome
