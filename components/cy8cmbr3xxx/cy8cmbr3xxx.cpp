#include "cy8cmbr3xxx.h"

#include <algorithm>
#include <cinttypes>
#include <cmath>

#include "esphome/core/log.h"

namespace esphome::cy8cmbr3xxx {

static const char *const TAG = "cy8cmbr3xxx";

// Retries per transfer while the chip wakes. A sleeping chip NACKs its address,
// wakes on the match and ACKs a later try (datasheet, "I2C Interface"). In
// practice it answers within a few tries.
static const uint8_t I2C_ATTEMPTS = 10;
// Arduino Wire buffers can be as small as 32 bytes, so the config moves in chunks.
static const size_t I2C_CHUNK = 32;
// A save takes about 220 ms, and the chip NACKs until it's done.
static const uint32_t SAVE_WAIT_MS = 300;
static const uint32_t RESET_WAIT_MS = 300;
static const uint32_t RETRY_MS = 100;
static const uint8_t MAX_PROBE_ATTEMPTS = 10;
static const uint32_t DEBUG_TIMEOUT_MS = 2000;
static const uint32_t DEBUG_READ_GAP_MS = 20;

uint16_t crc16_ccitt(const uint8_t *data, size_t len) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < len; i++) {
    crc ^= static_cast<uint16_t>(data[i]) << 8;
    for (uint8_t bit = 0; bit < 8; bit++)
      crc = (crc & 0x8000) ? static_cast<uint16_t>((crc << 1) ^ 0x1021) : static_cast<uint16_t>(crc << 1);
  }
  return crc;
}

void IRAM_ATTR CY8CMBR3xxxComponent::gpio_intr(CY8CMBR3xxxComponent *arg) { arg->interrupt_flag_ = true; }

i2c::ErrorCode CY8CMBR3xxxComponent::read_regs_(uint8_t reg, uint8_t *data, size_t len) {
  i2c::ErrorCode err = i2c::ERROR_OK;
  for (uint8_t attempt = 0; attempt < I2C_ATTEMPTS; attempt++) {
    err = this->read_register(reg, data, len);
    if (err == i2c::ERROR_OK)
      return err;
    delay(1);
  }
  return err;
}

i2c::ErrorCode CY8CMBR3xxxComponent::write_regs_(uint8_t reg, const uint8_t *data, size_t len) {
  i2c::ErrorCode err = i2c::ERROR_OK;
  for (uint8_t attempt = 0; attempt < I2C_ATTEMPTS; attempt++) {
    err = this->write_register(reg, data, len);
    if (err == i2c::ERROR_OK)
      return err;
    delay(1);
  }
  return err;
}

bool CY8CMBR3xxxComponent::write_command_(uint8_t command) {
  return this->write_regs_(REG_CTRL_CMD, &command, 1) == i2c::ERROR_OK;
}

void CY8CMBR3xxxComponent::fail_(const LogString *message) {
  this->state_ = State::FAILED;
  this->error_ = message;
  this->mark_failed(message);
}

void CY8CMBR3xxxComponent::setup() {
  if (this->interrupt_pin_ != nullptr) {
    this->interrupt_pin_->setup();
    this->interrupt_pin_->attach_interrupt(&CY8CMBR3xxxComponent::gpio_intr, this, gpio::INTERRUPT_FALLING_EDGE);
  }
  this->probe_();
}

// Reads FAMILY_ID, DEVICE_ID and DEVICE_REV (0x8F-0x92), then checks the config.
void CY8CMBR3xxxComponent::probe_() {
  this->state_ = State::PROBING;
  uint8_t id[4];
  if (this->read_regs_(REG_FAMILY_ID, id, sizeof(id)) != i2c::ERROR_OK) {
    if (++this->probe_attempts_ >= MAX_PROBE_ATTEMPTS) {
      this->fail_(LOG_STR("No response"));
      return;
    }
    // Still booting (at power-up, or after CTRL_CMD 255).
    this->set_timeout("probe", RETRY_MS, [this]() { this->probe_(); });
    return;
  }
  this->probe_attempts_ = 0;
  uint16_t device_id = encode_uint16(id[2], id[1]);  // little endian
  this->device_rev_ = id[3];
  if (id[0] != FAMILY_ID) {
    ESP_LOGE(TAG, "Family ID 0x%02X, expected 0x%02X", id[0], FAMILY_ID);
    this->fail_(LOG_STR("Not a CY8CMBR3xxx"));
    return;
  }
  if (device_id != this->device_id_) {
    // Writing one model's image to another would misconfigure its pins.
    ESP_LOGE(TAG, "Device ID %u, but the config is for %u", device_id, this->device_id_);
    this->fail_(LOG_STR("Wrong model"));
    return;
  }
  this->check_config_();
}

void CY8CMBR3xxxComponent::check_config_() {
  if (this->reapply_pending_) {
    // apply_config() changed the image mid-check or mid-write: compare afresh.
    this->reapply_pending_ = false;
    this->config_written_ = false;
  }
  uint8_t chip[CONFIG_IMAGE_LENGTH];
  for (size_t off = 0; off < CONFIG_IMAGE_LENGTH; off += I2C_CHUNK) {
    if (this->read_regs_(off, chip + off, I2C_CHUNK) != i2c::ERROR_OK) {
      this->fail_(LOG_STR("Config read failed"));
      return;
    }
  }

  uint16_t stored_crc = encode_uint16(chip[REG_CONFIG_CRC + 1], chip[REG_CONFIG_CRC]);
  uint16_t image_crc = encode_uint16(this->config_image_[REG_CONFIG_CRC + 1], this->config_image_[REG_CONFIG_CRC]);
  // The chip only saves a config whose CRC matches, so a stored config that checks
  // out under our CRC shows the algorithm and byte order are right.
  bool self_check = crc16_ccitt(chip, CONFIG_DATA_LENGTH) == stored_crc;
  ESP_LOGD(TAG, "Chip config CRC 0x%04X (%s our CRC), ours 0x%04X", stored_crc,
           self_check ? "matches" : "does NOT match", image_crc);
  bool boot_check = !this->boot_read_;
  if (boot_check) {
    this->boot_read_ = true;
    this->boot_chip_crc_ = stored_crc;
    this->boot_crc_self_check_ = self_check;
  }

  if (std::equal(chip, chip + CONFIG_IMAGE_LENGTH, this->config_image_)) {
    ESP_LOGI(TAG, "%s", this->config_written_ ? "Config written and verified" : "Config matches");
    this->state_ = State::READY;
    this->read_status_();
    return;
  }

  size_t differ = 0;
  for (size_t i = 0; i < CONFIG_IMAGE_LENGTH; i++) {
    if (chip[i] == this->config_image_[i])
      continue;
    if (differ++ < 8)
      ESP_LOGD(TAG, "  0x%02X: chip 0x%02X, config 0x%02X", (unsigned) i, chip[i], this->config_image_[i]);
  }

  if (boot_check)
    this->boot_bytes_differ_ = differ;

  if (stored_crc == image_crc) {
    // Same CRC, different bytes: the chip reads some bits back differently from
    // how they were written. Rewriting wouldn't change that, and would wear its flash.
    ESP_LOGW(TAG, "%u config bytes read back differently, but the CRC matches; not rewriting", (unsigned) differ);
    this->state_ = State::READY;
    this->read_status_();
    return;
  }
  if (this->config_written_) {
    ESP_LOGE(TAG, "%u config bytes still differ after the write", (unsigned) differ);
    this->fail_(LOG_STR("Config didn't stick"));
    return;
  }

  ESP_LOGI(TAG, "Config differs in %u bytes; writing it", (unsigned) differ);
  for (size_t off = 0; off < CONFIG_IMAGE_LENGTH; off += I2C_CHUNK) {
    if (this->write_regs_(off, this->config_image_ + off, I2C_CHUNK) != i2c::ERROR_OK) {
      this->fail_(LOG_STR("Config write failed"));
      return;
    }
  }
  if (!this->write_command_(CMD_SAVE_CHECK_CRC)) {
    this->fail_(LOG_STR("Save command failed"));
    return;
  }
  this->state_ = State::SAVING;
  this->probe_attempts_ = 0;
  this->set_timeout("save", SAVE_WAIT_MS, [this]() { this->save_done_(); });
}

void CY8CMBR3xxxComponent::save_done_() {
  uint8_t cmd = 0xFF, err = 0xFF;
  if (this->read_regs_(REG_CTRL_CMD, &cmd, 1) != i2c::ERROR_OK || cmd != 0) {
    if (++this->probe_attempts_ >= MAX_PROBE_ATTEMPTS) {
      this->fail_(LOG_STR("Save didn't finish"));
      return;
    }
    this->set_timeout("save", RETRY_MS, [this]() { this->save_done_(); });
    return;
  }
  this->probe_attempts_ = 0;
  if (this->read_regs_(REG_CTRL_CMD_ERR, &err, 1) != i2c::ERROR_OK) {
    this->fail_(LOG_STR("Save status read failed"));
    return;
  }
  if (err == 254) {
    // Our CRC disagrees with the chip's. Ask the chip for its own, for the log.
    ESP_LOGE(TAG, "Save refused: the chip computed a different CRC");
    if (this->write_command_(CMD_CALC_CRC)) {
      this->state_ = State::CHECK_CRC;
      this->set_timeout("save", SAVE_WAIT_MS, [this]() {
        uint8_t crc[2];
        if (this->read_regs_(REG_CALC_CRC, crc, 2) == i2c::ERROR_OK) {
          ESP_LOGE(TAG, "Chip CRC 0x%04X, ours 0x%04X", encode_uint16(crc[1], crc[0]),
                   encode_uint16(this->config_image_[REG_CONFIG_CRC + 1], this->config_image_[REG_CONFIG_CRC]));
        }
        this->fail_(LOG_STR("Config CRC rejected"));
      });
      return;
    }
    this->fail_(LOG_STR("Config CRC rejected"));
    return;
  }
  if (err != 0) {
    ESP_LOGE(TAG, "Save failed, CTRL_CMD_ERR %u", err);  // 253: flash write failed
    this->fail_(LOG_STR("Config save failed"));
    return;
  }
  // The saved config takes effect after a reset.
  ESP_LOGI(TAG, "Config saved; resetting the chip");
  this->config_written_ = true;
  this->write_command_(CMD_SOFTWARE_RESET);
  this->state_ = State::RESETTING;
  this->set_timeout("reset", RESET_WAIT_MS, [this]() { this->probe_(); });
}

void CY8CMBR3xxxComponent::loop() {
  if (this->state_ != State::READY)
    return;
  if (this->interrupt_flag_) {
    this->interrupt_flag_ = false;
    this->read_status_();
  }
  this->process_debug_queue_();
}

void CY8CMBR3xxxComponent::update() {
  // With an interrupt pin this is the fallback; without one, it's how status is read.
  if (this->state_ == State::READY)
    this->read_status_();
}

// BUTTON_STAT (0xAA, 16 bit), LATCHED_BUTTON_STAT (0xAC), PROX_STAT (0xAE).
void CY8CMBR3xxxComponent::read_status_() {
  uint8_t buf[5];
  if (this->read_regs_(REG_BUTTON_STAT, buf, sizeof(buf)) != i2c::ERROR_OK) {
    if (++this->failed_retries_ == 3)
      this->status_set_warning("Status read failed");
    return;
  }
  if (this->failed_retries_ != 0) {
    this->failed_retries_ = 0;
    this->status_clear_warning();
  }
  uint16_t touch = encode_uint16(buf[1], buf[0]);
  for (auto *listener : this->listeners_)
    listener->on_status(touch, buf[4]);
}

bool CY8CMBR3xxxComponent::read_difference_count(uint8_t channel, uint16_t &count) {
  if (this->state_ != State::READY || channel >= this->num_sensors_)
    return false;
  // SYNC_COUNTER0 (0xB9), DIFFERENCE_COUNT_SENSOR0-15 (0xBA-0xD9), GPO_DATA (0xDA),
  // SYNC_COUNTER1 (0xDB). The counts are consistent when the two counters match.
  uint8_t buf[REG_SYNC_COUNTER1 - REG_SYNC_COUNTER0 + 1];
  for (uint8_t attempt = 0; attempt < 3; attempt++) {
    if (this->read_regs_(REG_SYNC_COUNTER0, buf, sizeof(buf)) != i2c::ERROR_OK)
      return false;
    if ((buf[0] & 0x0F) == (buf[sizeof(buf) - 1] & 0x0F)) {
      count = encode_uint16(buf[2 + 2 * channel], buf[1 + 2 * channel]);
      return true;
    }
  }
  return false;
}

void CY8CMBR3xxxComponent::request_debug_data(CY8CMBR3xxxDebugListener *listener) {
  if (std::find(this->debug_queue_.begin(), this->debug_queue_.end(), listener) == this->debug_queue_.end())
    this->debug_queue_.push_back(listener);
}

// Debug data is for one sensor at a time: write SENSOR_ID, then wait for
// DEBUG_SENSOR_ID to follow it. Every queued listener on that channel is served
// from the same read.
void CY8CMBR3xxxComponent::process_debug_queue_() {
  if (this->debug_queue_.empty())
    return;
  uint32_t now = millis();
  if (this->debug_channel_ < 0) {
    uint8_t channel = this->debug_queue_.front()->get_channel();
    if (this->write_regs_(REG_SENSOR_ID, &channel, 1) != i2c::ERROR_OK)
      return;  // try again next loop
    this->debug_channel_ = channel;
    this->debug_started_ = now;
    this->debug_last_read_ = now;
    return;
  }
  if (now - this->debug_last_read_ < DEBUG_READ_GAP_MS)
    return;
  this->debug_last_read_ = now;

  // SYNC_COUNTER1 (0xDB), DEBUG_SENSOR_ID, DEBUG_CP, DEBUG_DIFFERENCE_COUNT0,
  // DEBUG_BASELINE0 (0xE0), DEBUG_RAW_COUNT0 (0xE2), DEBUG_AVG_RAW_COUNT0, -, SYNC_COUNTER2 (0xE7)
  uint8_t buf[13];
  bool valid = this->read_regs_(REG_SYNC_COUNTER1, buf, sizeof(buf)) == i2c::ERROR_OK &&
               buf[1] == this->debug_channel_ && (buf[0] & 0x0F) == (buf[12] & 0x0F);
  bool timed_out = now - this->debug_started_ > DEBUG_TIMEOUT_MS;
  if (!valid && !timed_out)
    return;
  if (!valid)
    ESP_LOGW(TAG, "No debug data for channel %d", this->debug_channel_);

  uint8_t channel = this->debug_channel_;
  this->debug_channel_ = -1;
  auto served = std::stable_partition(this->debug_queue_.begin(), this->debug_queue_.end(),
                                      [channel](CY8CMBR3xxxDebugListener *l) { return l->get_channel() != channel; });
  std::vector<CY8CMBR3xxxDebugListener *> done(served, this->debug_queue_.end());
  this->debug_queue_.erase(served, this->debug_queue_.end());
  for (auto *listener : done)
    listener->on_debug_data(valid, buf[2], encode_uint16(buf[6], buf[5]), encode_uint16(buf[8], buf[7]));
}

void CY8CMBR3xxxComponent::reset_proximity_filter(uint8_t channel) {
  if (this->state_ != State::READY || channel > 1)
    return;
  uint8_t cmd = 0xFF;
  // CTRL_CMD may only be written while it reads 0 (TRM 1.5.80).
  if (this->read_regs_(REG_CTRL_CMD, &cmd, 1) != i2c::ERROR_OK || cmd != 0) {
    ESP_LOGW(TAG, "Busy; proximity filter %u not reset", channel);
    return;
  }
  this->write_command_(CMD_RESET_PROX0_FILTER + channel);
}

bool CY8CMBR3xxxComponent::is_proximity_channel_(uint8_t channel) const {
  if (channel < 2 && (this->config_image_[REG_PROX_EN] & (1 << channel)))
    return true;
  ESP_LOGW(TAG, "Channel %u isn't a proximity channel", channel);
  return false;
}

bool CY8CMBR3xxxComponent::set_proximity_filter(ProximityFilter filter) {
  if (filter > PROXIMITY_FILTER_HIGH)
    return false;
  if (filter == PROXIMITY_FILTER_OFF) {
    this->config_image_[REG_PROX_CFG] &= ~0x80;
    return true;
  }
  // ALP_FILTER_K: 4 low, 5 medium, 6 high attenuation.
  this->config_image_[REG_PROX_CFG] |= 0x80;
  this->config_image_[REG_PROX_CFG2] = (this->config_image_[REG_PROX_CFG2] & 0xF8) | (3 + filter);
  return true;
}

bool CY8CMBR3xxxComponent::set_proximity_filter(const std::string &name) {
  static const char *const NAMES[] = {"off", "low", "medium", "high"};
  for (uint8_t i = 0; i < 4; i++) {
    if (name == NAMES[i])
      return this->set_proximity_filter(static_cast<ProximityFilter>(i));
  }
  ESP_LOGW(TAG, "Unknown proximity filter '%s'", name.c_str());
  return false;
}

bool CY8CMBR3xxxComponent::set_proximity_threshold(uint8_t channel, uint8_t threshold) {
  if (!this->is_proximity_channel_(channel))
    return false;
  uint16_t touch = encode_uint16(this->config_image_[REG_PROX_TOUCH_TH0 + 2 * channel + 1],
                                 this->config_image_[REG_PROX_TOUCH_TH0 + 2 * channel]);
  // TRM 1.5.9: 31-200, and below the proximity touch threshold.
  if (threshold < 31 || threshold > 200 || threshold >= touch) {
    ESP_LOGW(TAG, "Proximity threshold %u out of range (31-200, below %u)", threshold, touch);
    return false;
  }
  this->config_image_[REG_BASE_THRESHOLD0 + channel] = threshold;
  return true;
}

bool CY8CMBR3xxxComponent::set_proximity_positive_threshold(uint8_t channel, uint8_t counts) {
  if (!this->is_proximity_channel_(channel))
    return false;
  this->config_image_[REG_PROX_POSITIVE_TH0 + channel] = counts;
  return true;
}

bool CY8CMBR3xxxComponent::set_proximity_negative_threshold(uint8_t channel, uint8_t counts) {
  if (!this->is_proximity_channel_(channel))
    return false;
  this->config_image_[REG_PROX_NEGATIVE_TH0 + channel] = counts;
  return true;
}

bool CY8CMBR3xxxComponent::set_refresh_interval(uint32_t ms) {
  // REFRESH_CTRL counts 20 ms steps, 1-25.
  if (ms < 20 || ms > 500) {
    ESP_LOGW(TAG, "Refresh interval %" PRIu32 " ms out of range (20-500)", ms);
    return false;
  }
  this->config_image_[REG_REFRESH_CTRL] = (ms + 10) / 20;
  return true;
}

void CY8CMBR3xxxComponent::apply_config() {
  uint16_t crc = crc16_ccitt(this->config_image_, CONFIG_DATA_LENGTH);
  this->config_image_[REG_CONFIG_CRC] = crc & 0xFF;
  this->config_image_[REG_CONFIG_CRC + 1] = crc >> 8;
  switch (this->state_) {
    case State::READY:
      // The usual check: writes, saves and resets only if the chip differs.
      this->config_written_ = false;
      this->state_ = State::PROBING;
      this->check_config_();
      break;
    case State::FAILED:
      ESP_LOGW(TAG, "Not applying the config: the chip has failed");
      break;
    default:
      // Before setup or mid-write: the next check picks it up.
      this->reapply_pending_ = true;
      break;
  }
}

void CY8CMBR3xxxComponent::dump_config() {
  ESP_LOGCONFIG(TAG,
                "CY8CMBR3xxx:\n"
                "  Device ID: %u, revision %u\n"
                "  Sensors: %u",
                this->device_id_, this->device_rev_, this->num_sensors_);
  LOG_I2C_DEVICE(this);
  LOG_PIN("  Interrupt Pin: ", this->interrupt_pin_);
  LOG_UPDATE_INTERVAL(this);
  if (this->boot_read_) {
    // The CRC check proves our CRC algorithm and byte order on this chip.
    ESP_LOGCONFIG(TAG, "  Chip config at boot: CRC 0x%04X, %s our CRC, %u bytes differed from ours",
                  this->boot_chip_crc_, this->boot_crc_self_check_ ? "matches" : "does NOT match",
                  this->boot_bytes_differ_);
  }
  if (this->state_ == State::READY) {
    ESP_LOGCONFIG(TAG, "  Config: %s", this->config_written_ ? "written and saved this boot" : "matched");
  } else if (this->error_ != nullptr) {
    ESP_LOGE(TAG, "  %s", LOG_STR_ARG(this->error_));
  } else {
    ESP_LOGCONFIG(TAG, "  Config: in progress");
  }
}

}  // namespace esphome::cy8cmbr3xxx
