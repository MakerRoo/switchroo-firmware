#pragma once

#include <cstring>
#include <string>
#include <vector>

#include "esphome/components/i2c/i2c.h"
#include "esphome/core/automation.h"
#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome::cy8cmbr3xxx {

// Registers (CY8CMBR3xxx Registers TRM 001-91082 Rev *E, 1.5)
static const uint8_t REG_BASE_THRESHOLD0 = 0x0C;
static const uint8_t REG_PROX_EN = 0x26;
static const uint8_t REG_PROX_CFG = 0x27;
static const uint8_t REG_PROX_CFG2 = 0x28;
static const uint8_t REG_PROX_TOUCH_TH0 = 0x2A;
static const uint8_t REG_PROX_POSITIVE_TH0 = 0x35;
static const uint8_t REG_PROX_NEGATIVE_TH0 = 0x39;
static const uint8_t REG_REFRESH_CTRL = 0x52;
static const uint8_t REG_CONFIG_CRC = 0x7E;
static const uint8_t REG_SENSOR_ID = 0x82;
static const uint8_t REG_CTRL_CMD = 0x86;
static const uint8_t REG_CTRL_CMD_ERR = 0x89;
static const uint8_t REG_SYSTEM_STATUS = 0x8A;
static const uint8_t REG_FAMILY_ID = 0x8F;
static const uint8_t REG_DEVICE_ID = 0x90;
static const uint8_t REG_DEVICE_REV = 0x92;
static const uint8_t REG_CALC_CRC = 0x94;
static const uint8_t REG_BUTTON_STAT = 0xAA;
static const uint8_t REG_SYNC_COUNTER0 = 0xB9;
static const uint8_t REG_SYNC_COUNTER1 = 0xDB;

static const uint8_t CMD_SAVE_CHECK_CRC = 2;
static const uint8_t CMD_CALC_CRC = 3;
static const uint8_t CMD_RESET_PROX0_FILTER = 9;
static const uint8_t CMD_SOFTWARE_RESET = 255;

static const uint8_t FAMILY_ID = 0x9A;
static const size_t CONFIG_IMAGE_LENGTH = 128;
static const size_t CONFIG_DATA_LENGTH = 126;

/// The advanced low-pass (ALP) filter on the proximity sensors (PROX_CFG bit 7,
/// PROX_CFG2 ALP_FILTER_K 4/5/6). It filters harder at higher K: more range and
/// less noise, but a slower response.
enum ProximityFilter : uint8_t {
  PROXIMITY_FILTER_OFF,
  PROXIMITY_FILTER_LOW,
  PROXIMITY_FILTER_MEDIUM,
  PROXIMITY_FILTER_HIGH,
};

/// CRC16-CCITT as the chip computes CONFIG_CRC (polynomial 0x1021, seed 0xFFFF).
uint16_t crc16_ccitt(const uint8_t *data, size_t len);

/// Called with each status read: touch bits (BUTTON_STAT) and proximity bits (PROX_STAT).
class CY8CMBR3xxxListener {
 public:
  virtual void on_status(uint16_t touch, uint8_t proximity) = 0;
};

/// A sensor that needs DEBUG_xxx data for one channel (selected by SENSOR_ID).
class CY8CMBR3xxxDebugListener {
 public:
  virtual uint8_t get_channel() const = 0;
  /// Called once with the channel's debug data, or with valid = false after a timeout.
  virtual void on_debug_data(bool valid, uint8_t cp_pf, uint16_t baseline, uint16_t raw_count) = 0;
};

class CY8CMBR3xxxComponent : public PollingComponent, public i2c::I2CDevice {
 public:
  void set_config_image(const uint8_t *image) { std::memcpy(this->config_image_, image, CONFIG_IMAGE_LENGTH); }
  void set_device_id(uint16_t device_id) { this->device_id_ = device_id; }
  void set_num_sensors(uint8_t num_sensors) { this->num_sensors_ = num_sensors; }
  void set_interrupt_pin(InternalGPIOPin *pin) { this->interrupt_pin_ = pin; }
  void register_listener(CY8CMBR3xxxListener *listener) { this->listeners_.push_back(listener); }

  void setup() override;
  void loop() override;
  void update() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  bool is_ready() const { return this->state_ == State::READY; }
  /// DIFFERENCE_COUNT_SENSORn, read with the sync counters checked. False if not ready or the read failed.
  bool read_difference_count(uint8_t channel, uint16_t &count);
  /// Queue a DEBUG_xxx read for the listener's channel; its on_debug_data() is called from loop().
  void request_debug_data(CY8CMBR3xxxDebugListener *listener);
  /// CTRL_CMD 9 or 10: reset the proximity filter of channel 0 or 1.
  void reset_proximity_filter(uint8_t channel);

  // Runtime tuning. The setters change the config image in RAM and return false
  // (changing nothing) for a value out of range; apply_config() then writes it.
  // Called before setup (from a restored number, say), they change what the
  // boot check writes. Changes don't survive a reboot unless set again.
  bool set_proximity_filter(ProximityFilter filter);  // both proximity channels
  bool set_proximity_filter(const std::string &name);  // "off", "low", "medium" or "high"
  bool set_proximity_threshold(uint8_t channel, uint8_t threshold);
  bool set_proximity_positive_threshold(uint8_t channel, uint8_t counts);
  bool set_proximity_negative_threshold(uint8_t channel, uint8_t counts);
  bool set_refresh_interval(uint32_t ms);
  /// Writes the image if it changed: a flash save and a chip reset (about
  /// 0.5 s with no touch status). Each save wears the chip's flash, so don't
  /// call this in a loop.
  void apply_config();

 protected:
  enum class State : uint8_t {
    PROBING,
    SAVING,     // CTRL_CMD 2 sent, waiting for it to finish
    CHECK_CRC,  // CTRL_CMD 3 sent after a CRC error, for the log
    RESETTING,  // CTRL_CMD 255 sent, waiting for the chip to boot
    READY,
    FAILED,
  };

  // The chip NACKs while it wakes from a low-power state, so every transfer retries.
  i2c::ErrorCode read_regs_(uint8_t reg, uint8_t *data, size_t len);
  i2c::ErrorCode write_regs_(uint8_t reg, const uint8_t *data, size_t len);
  bool write_command_(uint8_t command);

  void probe_();
  void check_config_();
  void save_done_();
  void reset_done_();
  void read_status_();
  void process_debug_queue_();
  void fail_(const LogString *message);

  static void gpio_intr(CY8CMBR3xxxComponent *arg);

  bool is_proximity_channel_(uint8_t channel) const;

  uint8_t config_image_[CONFIG_IMAGE_LENGTH]{};
  uint16_t device_id_{0};
  uint8_t num_sensors_{0};
  InternalGPIOPin *interrupt_pin_{nullptr};
  std::vector<CY8CMBR3xxxListener *> listeners_;
  std::vector<CY8CMBR3xxxDebugListener *> debug_queue_;

  State state_{State::PROBING};
  volatile bool interrupt_flag_{false};
  bool config_written_{false};  // written this boot; checked once more after the reset
  bool reapply_pending_{false};  // apply_config() while a check or write was in progress
  // What the first read this boot found, for dump_config() (setup runs before a log client connects).
  uint16_t boot_chip_crc_{0};
  bool boot_crc_self_check_{false};
  uint8_t boot_bytes_differ_{0};
  bool boot_read_{false};
  uint8_t device_rev_{0};
  uint8_t probe_attempts_{0};
  uint8_t failed_retries_{0};
  const LogString *error_{nullptr};

  // The debug read in progress: SENSOR_ID written, waiting for DEBUG_SENSOR_ID to follow.
  int16_t debug_channel_{-1};
  uint32_t debug_started_{0};
  uint32_t debug_last_read_{0};
};

template<typename... Ts>
class ResetProximityFilterAction : public Action<Ts...>, public Parented<CY8CMBR3xxxComponent> {
 public:
  void set_channel(uint8_t channel) { this->channel_ = channel; }
  void play(const Ts &...x) override { this->parent_->reset_proximity_filter(this->channel_); }

 protected:
  uint8_t channel_{0};
};

template<typename... Ts> class TuneAction : public Action<Ts...>, public Parented<CY8CMBR3xxxComponent> {
 public:
  TEMPLATABLE_VALUE(std::string, proximity_filter)
  TEMPLATABLE_VALUE(uint32_t, refresh_interval)
  TEMPLATABLE_VALUE(uint8_t, threshold)
  TEMPLATABLE_VALUE(uint8_t, positive_threshold)
  TEMPLATABLE_VALUE(uint8_t, negative_threshold)
  void set_channel(uint8_t channel) { this->channel_ = channel; }

  void play(const Ts &...x) override {
    auto *hub = this->parent_;
    if (this->proximity_filter_.has_value()) {
      hub->set_proximity_filter(this->proximity_filter_.value(x...));
    }
    if (this->refresh_interval_.has_value())
      hub->set_refresh_interval(this->refresh_interval_.value(x...));
    if (this->threshold_.has_value())
      hub->set_proximity_threshold(this->channel_, this->threshold_.value(x...));
    if (this->positive_threshold_.has_value())
      hub->set_proximity_positive_threshold(this->channel_, this->positive_threshold_.value(x...));
    if (this->negative_threshold_.has_value())
      hub->set_proximity_negative_threshold(this->channel_, this->negative_threshold_.value(x...));
    hub->apply_config();
  }

 protected:
  uint8_t channel_{0};
};

}  // namespace esphome::cy8cmbr3xxx
