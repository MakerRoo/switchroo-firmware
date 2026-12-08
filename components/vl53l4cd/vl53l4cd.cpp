// VL53L4CD time-of-flight distance sensor, ported from ST's VL53L4CD Ultra Lite Driver (ULD)
// v2.2.3 (STSW-IMG026). The register sequence and the default configuration come from the ULD's
// VL53L4CD_api.c; see LICENSE.txt in this folder. The structure follows ESPHome's vl53l1x.

#include "vl53l4cd.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

#include <cmath>

namespace esphome::vl53l4cd {

static const char *const TAG = "vl53l4cd";

static constexpr uint8_t DEFAULT_ADDRESS = 0x29;
static constexpr uint16_t MODEL_ID = 0xEBAA;

static constexpr uint16_t I2C_SLAVE_DEVICE_ADDRESS = 0x0001;
static constexpr uint16_t OSC_FREQUENCY = 0x0006;
static constexpr uint16_t VHV_CONFIG_TIMEOUT_MACROP_LOOP_BOUND = 0x0008;
static constexpr uint16_t VHV_CONFIG_INIT = 0x000B;
static constexpr uint16_t XTALK_PLANE_OFFSET_KCPS = 0x0016;
static constexpr uint16_t XTALK_X_PLANE_GRADIENT_KCPS = 0x0018;
static constexpr uint16_t XTALK_Y_PLANE_GRADIENT_KCPS = 0x001A;
static constexpr uint16_t RANGE_OFFSET_MM = 0x001E;
static constexpr uint16_t INNER_OFFSET_MM = 0x0020;
static constexpr uint16_t OUTER_OFFSET_MM = 0x0022;
static constexpr uint16_t ULD_INIT_0024 = 0x0024;  // undocumented, set by SensorInit
static constexpr uint16_t DEFAULT_CONFIG_START = 0x002D;
static constexpr uint16_t GPIO_TIO_HV_STATUS = 0x0031;
static constexpr uint16_t RANGE_CONFIG_A = 0x005E;
static constexpr uint16_t RANGE_CONFIG_B = 0x0061;
static constexpr uint16_t RANGE_CONFIG_SIGMA_THRESH = 0x0064;
static constexpr uint16_t MIN_COUNT_RATE_RTN_LIMIT_MCPS = 0x0066;
static constexpr uint16_t INTERMEASUREMENT_MS = 0x006C;
static constexpr uint16_t SYSTEM_INTERRUPT_CLEAR = 0x0086;
static constexpr uint16_t SYSTEM_START = 0x0087;
static constexpr uint16_t RESULT_RANGE_STATUS = 0x0089;
static constexpr uint16_t RESULT_OSC_CALIBRATE_VAL = 0x00DE;
static constexpr uint16_t FIRMWARE_SYSTEM_STATUS = 0x00E5;
static constexpr uint16_t IDENTIFICATION_MODEL_ID = 0x010F;

static constexpr uint8_t START_CONTINUOUS = 0x21;
static constexpr uint8_t START_AUTONOMOUS = 0x40;  // also starts the VHV calibration in SensorInit
static constexpr uint8_t STOP_RANGING = 0x80;
static constexpr uint8_t FIRMWARE_BOOTED = 0x03;

// RESULT_RANGE_STATUS (0x89) through RESULT_DISTANCE (0x96-0x97)
static constexpr size_t RESULT_LENGTH = 15;
static constexpr uint32_t VHV_TIMEOUT_MS = 1000;
static constexpr uint8_t MAX_I2C_FAILURES = 5;

// ULD VL53L4CD_DEFAULT_CONFIGURATION, registers 0x2D to 0x87. Bytes the ULD marks "not
// user-modifiable" are kept as they are; the comments name the ones it documents.
static const uint8_t DEFAULT_CONFIG[] = {
    0x00,  // 0x2D: I2C fast mode plus off
    // 0x2E/0x2F: bit 0 set for I2C and GPIO1 pull-ups at AVDD rather than 1.8 V. The ULD ships
    // 0x00; ESPHome's vl53l1x sets 0x01, since ESPHome boards pull up to 3.3 V.
    0x01,  // 0x2E
    0x01,  // 0x2F
    0x11,  // 0x30: GPIO_HV_MUX_CTRL, bit 4 set: interrupt active low
    0x02,  // 0x31: GPIO_TIO_HV_STATUS
    0x00, 0x02, 0x08, 0x00, 0x08, 0x10, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00,  // 0x32-0x3D
    0xFF, 0x00, 0x0F, 0x00, 0x00, 0x00, 0x00, 0x00,                          // 0x3E-0x45
    0x20,  // 0x46: interrupt on new sample ready
    0x0B, 0x00, 0x00, 0x02, 0x14, 0x21, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x00,  // 0x47-0x53
    0xC8, 0x00, 0x00, 0x38, 0xFF, 0x01, 0x00, 0x08, 0x00, 0x00,                    // 0x54-0x5D
    0x01, 0xCC, 0x07, 0x01, 0xF1, 0x05,                                            // 0x5E-0x63
    0x00, 0xA0,  // 0x64-0x65: sigma threshold (14.2 mm)
    0x00, 0x80,  // 0x66-0x67: minimum signal rate (9.7 MCPS)
    0x08, 0x38, 0x00, 0x00,  // 0x68-0x6B
    0x00, 0x00, 0x0F, 0x89,  // 0x6C-0x6F: inter-measurement period
    0x00, 0x00,              // 0x70-0x71
    0x00, 0x00, 0x00, 0x00,  // 0x72-0x75: distance thresholds
    0x00, 0x01, 0x07, 0x05, 0x06, 0x06, 0x00, 0x00, 0x02, 0xC7, 0xFF, 0x9B, 0x00, 0x00, 0x00, 0x01,  // 0x76-0x85
    0x00,  // 0x86: interrupt clear
    0x00,  // 0x87: start/stop ranging
};
static_assert(sizeof(DEFAULT_CONFIG) == 0x87 - 0x2D + 1, "ULD default config covers 0x2D-0x87");

// ULD GetResult: the chip's raw range status (bits 4:0) to the ULD's status code. 255 = other.
static const uint8_t RANGE_STATUS_MAP[24] = {255, 255, 255, 5,  2,   4,   1,   7,   3,  0,  255, 255,
                                             9,   13,  255, 255, 255, 255, 10, 6,   255, 255, 11, 12};

VL53L4CDSensor *VL53L4CDSensor::first_sensor = nullptr;  // NOLINT(cppcoreguidelines-avoid-non-const-global-variables)

VL53L4CDSensor::VL53L4CDSensor() {
  this->next_ = VL53L4CDSensor::first_sensor;
  VL53L4CDSensor::first_sensor = this;
}

void VL53L4CDSensor::setup() {
  // The first sensor to set up holds every sensor with an enable pin in reset, so each one
  // comes back at the default address only when its own setup() releases it.
  if (VL53L4CDSensor::first_sensor != nullptr) {
    for (auto *other = VL53L4CDSensor::first_sensor; other != nullptr; other = other->next_) {
      if (other->enable_pin_ != nullptr) {
        other->enable_pin_->setup();
        other->enable_pin_->digital_write(false);
      }
    }
    VL53L4CDSensor::first_sensor = nullptr;
  }

  const uint8_t final_address = this->address_;
  if (this->enable_pin_ != nullptr) {
    this->enable_pin_->digital_write(true);
    delay(2);
  }
  this->set_i2c_address(DEFAULT_ADDRESS);

  if (!this->wait_for_boot_()) {
    this->fail_(LOG_STR("Boot timeout"));
    return;
  }
  uint16_t model_id;
  if (!this->read_word16_(IDENTIFICATION_MODEL_ID, &model_id)) {
    this->fail_(LOG_STR(ESP_LOG_MSG_COMM_FAIL));
    return;
  }
  if (model_id != MODEL_ID) {
    ESP_LOGE(TAG, "Model ID 0x%04X, expected 0x%04X", model_id, MODEL_ID);
    this->fail_(LOG_STR("Wrong model ID"));
    return;
  }
  if (final_address != DEFAULT_ADDRESS) {
    if (!this->write_byte16_(I2C_SLAVE_DEVICE_ADDRESS, final_address & 0x7F)) {
      this->fail_(LOG_STR("Setting address failed"));
      return;
    }
    this->set_i2c_address(final_address);
  }

  // ULD SensorInit: load the default configuration (the address auto-increments, so it's one
  // write), then range once to run the VHV calibration. loop() finishes init when that's done.
  if (this->write_register16(DEFAULT_CONFIG_START, DEFAULT_CONFIG, sizeof(DEFAULT_CONFIG)) != i2c::ERROR_OK ||
      !this->write_byte16_(SYSTEM_START, START_AUTONOMOUS)) {
    this->fail_(LOG_STR(ESP_LOG_MSG_COMM_FAIL));
    return;
  }
  this->state_ = State::VHV;
  this->state_start_ = millis();
}

// A sensor that failed before it was re-addressed is still answering at 0x29, which would
// collide with the next sibling's bring-up, so hold it in reset.
void VL53L4CDSensor::fail_(const LogString *message) {
  if (this->enable_pin_ != nullptr)
    this->enable_pin_->digital_write(false);
  this->state_ = State::FAILED;
  this->mark_failed(message);
}

bool VL53L4CDSensor::wait_for_boot_() {
  for (uint8_t i = 0; i < 100; i++) {
    uint8_t status;
    if (this->read_byte16_(FIRMWARE_SYSTEM_STATUS, &status) && status == FIRMWARE_BOOTED)
      return true;
    delay(1);
  }
  return false;
}

// ULD CheckForDataReady. The config sets the interrupt active low (0x30 bit 4), so a result is
// ready when GPIO_TIO_HV_STATUS bit 0 reads 0.
bool VL53L4CDSensor::data_ready_(bool *ready) {
  uint8_t status;
  if (!this->read_byte16_(GPIO_TIO_HV_STATUS, &status))
    return false;
  *ready = (status & 0x01) == 0;
  return true;
}

// The rest of ULD SensorInit, then the YAML settings, then start ranging.
bool VL53L4CDSensor::finish_init_() {
  if (!this->write_byte16_(SYSTEM_INTERRUPT_CLEAR, 0x01) || !this->write_byte16_(SYSTEM_START, STOP_RANGING) ||
      !this->write_byte16_(VHV_CONFIG_TIMEOUT_MACROP_LOOP_BOUND, 0x09) || !this->write_byte16_(VHV_CONFIG_INIT, 0) ||
      !this->write_word16_(ULD_INIT_0024, 0x0500) || !this->set_range_timing_())
    return false;
  // SetOffset
  if (!this->write_word16_(RANGE_OFFSET_MM, static_cast<uint16_t>(this->offset_mm_ * 4)) ||
      !this->write_word16_(INNER_OFFSET_MM, 0) || !this->write_word16_(OUTER_OFFSET_MM, 0))
    return false;
  // SetXtalk
  if (!this->write_word16_(XTALK_X_PLANE_GRADIENT_KCPS, 0) || !this->write_word16_(XTALK_Y_PLANE_GRADIENT_KCPS, 0) ||
      !this->write_word16_(XTALK_PLANE_OFFSET_KCPS, static_cast<uint16_t>(this->xtalk_kcps_ << 9)))
    return false;
  // SetSigmaThreshold, SetSignalThreshold
  if (this->sigma_mm_ != 0 && !this->write_word16_(RANGE_CONFIG_SIGMA_THRESH, this->sigma_mm_ << 2))
    return false;
  if (this->signal_kcps_ != 0 &&
      !this->write_word16_(MIN_COUNT_RATE_RTN_LIMIT_MCPS, static_cast<uint16_t>(this->signal_kcps_ >> 3)))
    return false;
  // StartRanging
  return this->write_byte16_(SYSTEM_START, this->inter_measurement_ms_ == 0 ? START_CONTINUOUS : START_AUTONOMOUS);
}

// ULD SetRangeTiming, ported as is (including its 32-bit arithmetic). The YAML schema has
// already checked the budget (10-200 ms) and that a non-zero period is longer than it.
bool VL53L4CDSensor::set_range_timing_() {
  uint16_t osc_frequency;
  if (!this->read_word16_(OSC_FREQUENCY, &osc_frequency))
    return false;
  if (osc_frequency == 0) {
    ESP_LOGE(TAG, "Oscillator frequency reads 0");
    return false;
  }
  uint32_t timing_budget_us = this->budget_ms_ * 1000;
  const uint32_t macro_period_us = static_cast<uint32_t>(2304 * (0x40000000UL / osc_frequency)) >> 6;

  if (this->inter_measurement_ms_ == 0) {
    // Continuous
    if (!this->write_dword16_(INTERMEASUREMENT_MS, 0))
      return false;
    timing_budget_us -= 2500;
  } else {
    // Autonomous low power
    uint16_t clock_pll;
    if (!this->read_word16_(RESULT_OSC_CALIBRATE_VAL, &clock_pll))
      return false;
    clock_pll &= 0x3FF;
    const float period = 1.055f * static_cast<float>(this->inter_measurement_ms_) * static_cast<float>(clock_pll);
    if (!this->write_dword16_(INTERMEASUREMENT_MS, static_cast<uint32_t>(period)))
      return false;
    timing_budget_us -= 4300;
    timing_budget_us /= 2;
  }

  timing_budget_us <<= 12;
  auto encode = [timing_budget_us, macro_period_us](uint32_t factor) -> uint16_t {
    const uint32_t tmp = (macro_period_us * factor) >> 6;
    uint32_t ls_byte = ((timing_budget_us + (tmp >> 1)) / tmp) - 1;
    uint16_t ms_byte = 0;
    while ((ls_byte & 0xFFFFFF00U) > 0U) {
      ls_byte >>= 1;
      ms_byte++;
    }
    return static_cast<uint16_t>((ms_byte << 8) + (ls_byte & 0xFF));
  };
  return this->write_word16_(RANGE_CONFIG_A, encode(16)) && this->write_word16_(RANGE_CONFIG_B, encode(12));
}

// ULD GetResult and ClearInterrupt.
bool VL53L4CDSensor::read_result_() {
  uint8_t data[RESULT_LENGTH];
  if (this->read_register16(RESULT_RANGE_STATUS, data, sizeof(data)) != i2c::ERROR_OK ||
      !this->write_byte16_(SYSTEM_INTERRUPT_CLEAR, 0x01))
    return false;
  const uint8_t raw_status = data[0] & 0x1F;
  this->result_.status = raw_status < sizeof(RANGE_STATUS_MAP) ? RANGE_STATUS_MAP[raw_status] : raw_status;
  this->result_.signal_kcps = encode_uint16(data[5], data[6]) * 8U;
  this->result_.ambient_kcps = encode_uint16(data[7], data[8]) * 8U;
  this->result_.distance_mm = encode_uint16(data[13], data[14]);
  this->have_result_ = true;
  return true;
}

void VL53L4CDSensor::note_i2c_failure_() {
  if (this->i2c_failures_ < MAX_I2C_FAILURES) {
    if (++this->i2c_failures_ == MAX_I2C_FAILURES) {
      ESP_LOGW(TAG, "%u I2C failures in a row", MAX_I2C_FAILURES);
      this->status_set_warning();
    }
  }
}

void VL53L4CDSensor::loop() {
  const uint32_t now = millis();
  bool ready = false;

  if (this->state_ == State::VHV) {
    if (!this->data_ready_(&ready)) {
      this->note_i2c_failure_();
    } else if (ready) {
      if (!this->finish_init_()) {
        this->fail_(LOG_STR(ESP_LOG_MSG_COMM_FAIL));
        return;
      }
      ESP_LOGD(TAG, "Ranging");
      this->i2c_failures_ = 0;
      this->state_ = State::RANGING;
      this->last_result_ = now;
      return;
    }
    if (now - this->state_start_ > VHV_TIMEOUT_MS)
      this->fail_(LOG_STR("VHV calibration timeout"));
    return;
  }
  if (this->state_ != State::RANGING)
    return;

  // A result is due once per budget (continuous) or per period (autonomous); don't poll before.
  const uint32_t period = this->inter_measurement_ms_ == 0 ? this->budget_ms_ : this->inter_measurement_ms_;
  const uint32_t elapsed = now - this->last_result_;
  if (elapsed < period)
    return;
  if (!this->data_ready_(&ready)) {
    this->note_i2c_failure_();
    return;
  }
  if (!ready) {
    if (elapsed > period * 2 + 100 && !this->timed_out_) {
      ESP_LOGW(TAG, "No result for %" PRIu32 " ms", elapsed);
      this->timed_out_ = true;
      this->status_set_warning();
    }
    return;
  }
  if (!this->read_result_()) {
    this->note_i2c_failure_();
    return;
  }
  this->last_result_ = now;
  this->timed_out_ = false;
  if (this->i2c_failures_ != 0 || this->status_has_warning()) {
    this->i2c_failures_ = 0;
    this->status_clear_warning();
  }
}

void VL53L4CDSensor::update() {
  if (!this->have_result_)
    return;
  this->have_result_ = false;
  const Result &r = this->result_;
  this->publish_state(r.status == 0 ? r.distance_mm / 1000.0f : NAN);
  if (this->signal_rate_sensor_ != nullptr)
    this->signal_rate_sensor_->publish_state(r.signal_kcps);
  if (this->ambient_rate_sensor_ != nullptr)
    this->ambient_rate_sensor_->publish_state(r.ambient_kcps);
  if (this->range_status_sensor_ != nullptr)
    this->range_status_sensor_->publish_state(r.status);
}

void VL53L4CDSensor::dump_config() {
  LOG_SENSOR("", "VL53L4CD", this);
  LOG_UPDATE_INTERVAL(this);
  LOG_I2C_DEVICE(this);
  LOG_PIN("  Enable Pin: ", this->enable_pin_);
  ESP_LOGCONFIG(TAG,
                "  Timing Budget: %" PRIu32 " ms\n"
                "  Inter-measurement: %" PRIu32 " ms%s\n"
                "  Offset: %d mm\n"
                "  Crosstalk: %u kcps",
                this->budget_ms_, this->inter_measurement_ms_, this->inter_measurement_ms_ == 0 ? " (continuous)" : "",
                this->offset_mm_, this->xtalk_kcps_);
  if (this->sigma_mm_ != 0)
    ESP_LOGCONFIG(TAG, "  Sigma Threshold: %u mm", this->sigma_mm_);
  if (this->signal_kcps_ != 0)
    ESP_LOGCONFIG(TAG, "  Signal Threshold: %" PRIu32 " kcps", this->signal_kcps_);
  LOG_SENSOR("  ", "Signal Rate", this->signal_rate_sensor_);
  LOG_SENSOR("  ", "Ambient Rate", this->ambient_rate_sensor_);
  LOG_SENSOR("  ", "Range Status", this->range_status_sensor_);
  if (this->is_failed())
    ESP_LOGE(TAG, ESP_LOG_MSG_COMM_FAIL);
}

bool VL53L4CDSensor::write_byte16_(uint16_t reg, uint8_t value) {
  return this->write_register16(reg, &value, 1) == i2c::ERROR_OK;
}

bool VL53L4CDSensor::write_word16_(uint16_t reg, uint16_t value) {
  const uint8_t data[2] = {static_cast<uint8_t>(value >> 8), static_cast<uint8_t>(value)};
  return this->write_register16(reg, data, 2) == i2c::ERROR_OK;
}

bool VL53L4CDSensor::write_dword16_(uint16_t reg, uint32_t value) {
  const uint8_t data[4] = {static_cast<uint8_t>(value >> 24), static_cast<uint8_t>(value >> 16),
                           static_cast<uint8_t>(value >> 8), static_cast<uint8_t>(value)};
  return this->write_register16(reg, data, 4) == i2c::ERROR_OK;
}

bool VL53L4CDSensor::read_byte16_(uint16_t reg, uint8_t *value) {
  return this->read_register16(reg, value, 1) == i2c::ERROR_OK;
}

bool VL53L4CDSensor::read_word16_(uint16_t reg, uint16_t *value) {
  uint8_t data[2];
  if (this->read_register16(reg, data, 2) != i2c::ERROR_OK)
    return false;
  *value = encode_uint16(data[0], data[1]);
  return true;
}

}  // namespace esphome::vl53l4cd
