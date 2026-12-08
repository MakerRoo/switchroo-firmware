#pragma once

#include <cmath>

#include "esphome/components/sensor/sensor.h"
#include "esphome/core/component.h"
#include "../cy8cmbr3xxx.h"

namespace esphome::cy8cmbr3xxx {

enum class SensorType : uint8_t {
  DIFFERENCE_COUNT,
  RAW_COUNT,
  BASELINE,
  PARASITIC_CAPACITANCE,
};

class CY8CMBR3xxxSensor : public sensor::Sensor,
                          public PollingComponent,
                          public CY8CMBR3xxxDebugListener,
                          public Parented<CY8CMBR3xxxComponent> {
 public:
  void set_channel(uint8_t channel) { this->channel_ = channel; }
  void set_type(SensorType type) { this->type_ = type; }
  uint8_t get_channel() const override { return this->channel_; }

  void update() override {
    if (this->type_ != SensorType::DIFFERENCE_COUNT) {
      // Queued even before the hub is ready, and answered from its loop()
      // through on_debug_data(), so the first value comes soon after boot.
      this->parent_->request_debug_data(this);
      return;
    }
    if (!this->parent_->is_ready())
      return;
    uint16_t count;
    this->publish_state(this->parent_->read_difference_count(this->channel_, count) ? count : NAN);
  }

  void on_debug_data(bool valid, uint8_t cp_pf, uint16_t baseline, uint16_t raw_count) override {
    if (!valid) {
      this->publish_state(NAN);
      return;
    }
    switch (this->type_) {
      case SensorType::RAW_COUNT:
        this->publish_state(raw_count);
        break;
      case SensorType::BASELINE:
        this->publish_state(baseline);
        break;
      case SensorType::PARASITIC_CAPACITANCE:
        this->publish_state(cp_pf);
        break;
      default:
        break;
    }
  }

  void dump_config() override;

 protected:
  uint8_t channel_{0};
  SensorType type_{SensorType::DIFFERENCE_COUNT};
};

}  // namespace esphome::cy8cmbr3xxx
