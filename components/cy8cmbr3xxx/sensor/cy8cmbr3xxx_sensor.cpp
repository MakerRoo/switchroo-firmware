#include "cy8cmbr3xxx_sensor.h"

#include "esphome/core/log.h"

namespace esphome::cy8cmbr3xxx {

static const char *const TAG = "cy8cmbr3xxx.sensor";

void CY8CMBR3xxxSensor::dump_config() {
  LOG_SENSOR("", "CY8CMBR3xxx Sensor", this);
  ESP_LOGCONFIG(TAG, "  Channel: %u", this->channel_);
  LOG_UPDATE_INTERVAL(this);
}

}  // namespace esphome::cy8cmbr3xxx
