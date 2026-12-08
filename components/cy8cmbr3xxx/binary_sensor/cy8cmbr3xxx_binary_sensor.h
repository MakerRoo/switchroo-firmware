#pragma once

#include "esphome/components/binary_sensor/binary_sensor.h"
#include "../cy8cmbr3xxx.h"

namespace esphome::cy8cmbr3xxx {

/// One channel's touch (BUTTON_STAT) or proximity (PROX_STAT) status.
class CY8CMBR3xxxBinarySensor : public binary_sensor::BinarySensor, public CY8CMBR3xxxListener {
 public:
  void set_channel(uint8_t channel) { this->channel_ = channel; }
  void set_proximity(bool proximity) { this->proximity_ = proximity; }

  void on_status(uint16_t touch, uint8_t proximity) override {
    bool state = this->proximity_ ? (proximity >> this->channel_) & 1 : (touch >> this->channel_) & 1;
    this->publish_state(state);
  }

 protected:
  uint8_t channel_{0};
  bool proximity_{false};
};

}  // namespace esphome::cy8cmbr3xxx
