#pragma once

#include "esphome/components/i2c/i2c.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/core/component.h"
#include "esphome/core/gpio.h"

namespace esphome::vl53l4cd {

class VL53L4CDSensor : public sensor::Sensor, public PollingComponent, public i2c::I2CDevice {
 public:
  VL53L4CDSensor();

  void setup() override;
  void loop() override;
  void update() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  void set_enable_pin(GPIOPin *pin) { this->enable_pin_ = pin; }
  void set_timing_budget(uint32_t budget_ms) { this->budget_ms_ = budget_ms; }
  void set_inter_measurement(uint32_t period_ms) { this->inter_measurement_ms_ = period_ms; }
  void set_offset(int16_t offset_mm) { this->offset_mm_ = offset_mm; }
  void set_xtalk(uint16_t xtalk_kcps) { this->xtalk_kcps_ = xtalk_kcps; }
  void set_sigma_threshold(uint16_t sigma_mm) { this->sigma_mm_ = sigma_mm; }
  void set_signal_threshold(uint32_t signal_kcps) { this->signal_kcps_ = signal_kcps; }
  void set_signal_rate_sensor(sensor::Sensor *s) { this->signal_rate_sensor_ = s; }
  void set_ambient_rate_sensor(sensor::Sensor *s) { this->ambient_rate_sensor_ = s; }
  void set_range_status_sensor(sensor::Sensor *s) { this->range_status_sensor_ = s; }

 protected:
  enum class State : uint8_t { VHV, RANGING, FAILED };

  struct Result {
    uint8_t status;  // the ULD's status code, 0 = valid
    uint16_t distance_mm;
    uint32_t signal_kcps;
    uint32_t ambient_kcps;
  };

  void fail_(const LogString *message);
  bool wait_for_boot_();
  bool data_ready_(bool *ready);
  bool finish_init_();
  bool set_range_timing_();
  bool read_result_();
  void note_i2c_failure_();

  bool write_byte16_(uint16_t reg, uint8_t value);
  bool write_word16_(uint16_t reg, uint16_t value);
  bool write_dword16_(uint16_t reg, uint32_t value);
  bool read_byte16_(uint16_t reg, uint8_t *value);
  bool read_word16_(uint16_t reg, uint16_t *value);

  // Every instance, so the first setup() can hold all sensors with an enable pin in reset.
  static VL53L4CDSensor *first_sensor;  // NOLINT(cppcoreguidelines-avoid-non-const-global-variables)

  VL53L4CDSensor *next_{nullptr};
  GPIOPin *enable_pin_{nullptr};
  sensor::Sensor *signal_rate_sensor_{nullptr};
  sensor::Sensor *ambient_rate_sensor_{nullptr};
  sensor::Sensor *range_status_sensor_{nullptr};

  uint32_t budget_ms_{50};
  uint32_t inter_measurement_ms_{0};
  uint32_t signal_kcps_{0};  // 0 = the ULD default
  uint16_t xtalk_kcps_{0};
  uint16_t sigma_mm_{0};  // 0 = the ULD default
  int16_t offset_mm_{0};

  State state_{State::VHV};
  uint32_t state_start_{0};
  uint32_t last_result_{0};
  Result result_{};
  bool have_result_{false};
  bool timed_out_{false};
  uint8_t i2c_failures_{0};
};

}  // namespace esphome::vl53l4cd
