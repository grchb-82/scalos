#include "dodena_scale.h"

#include <cstring>

#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

namespace esphome::dodena_scale {

using dodena::ScaleEvent;
using dodena::ScaleMemory;
using dodena::ScaleState;

static const char *const TAG = "dodena_scale";

// Bei geändertem Aufbau von ScaleMemory erhöhen, damit alte Daten nicht falsch gelesen werden.
static constexpr const char *STORAGE_VERSION = "dodena_scale_v1_";
static constexpr uint32_t SENSOR_TIMEOUT_MS = 10000;
// Endanschläge des 24-Bit-Wandlers: Zelle nicht angeschlossen oder defekt.
static constexpr float RAW_LIMIT = 8388607.0f;
static constexpr float REORDER_HYSTERESIS_PERCENT = 2.0f;

static const char *event_text(ScaleEvent event) {
  switch (event) {
    case ScaleEvent::TARED:
      return "Tariert";
    case ScaleEvent::TARE_REJECTED:
      return "Tarierung abgelehnt: Gewicht nicht stabil";
    case ScaleEvent::CALIBRATED:
      return "Kalibriert";
    case ScaleEvent::CALIBRATION_REJECTED:
      return "Kalibrierung abgelehnt: erst tarieren, dann Referenzgewicht ruhig auflegen";
    case ScaleEvent::WITHDRAWAL:
      return "Verbrauch erfasst";
    case ScaleEvent::REFILL:
      return "Nachfüllung erkannt";
    case ScaleEvent::BOTTLE_ADDED:
      return "Flasche hinzugefügt";
    case ScaleEvent::BOTTLE_GONE:
      return "Flasche dauerhaft entfernt";
    case ScaleEvent::ADOPT_REJECTED:
      return "Übernahme abgelehnt: Gewicht nicht stabil";
    default:
      return "";
  }
}

// Sendet nur bei relevanter Änderung, damit Messrauschen das Thread-Netz nicht belastet.
static bool publish_if_changed(sensor::Sensor *sensor, float value, float min_change) {
  if (sensor == nullptr)
    return false;
  const bool was_unknown = !sensor->has_state() || std::isnan(sensor->state);
  if (std::isnan(value) ? (sensor->has_state() && was_unknown)
                        : (!was_unknown && std::fabs(value - sensor->state) < min_change))
    return false;
  sensor->publish_state(value);
  return true;
}

static bool publish_if_changed(binary_sensor::BinarySensor *sensor, bool value) {
  if (sensor == nullptr || (sensor->has_state() && sensor->state == value))
    return false;
  sensor->publish_state(value);
  return true;
}

static float setting(number::Number *number, float minimum, float fallback) {
  if (number == nullptr || std::isnan(number->state) || number->state < minimum)
    return fallback;
  return number->state;
}

void DodenaScale::setup() {
  this->storage_ =
      global_preferences->make_preference<ScaleMemory>(fnv1_hash(std::string(STORAGE_VERSION) + this->storage_key_), true);
  this->read_settings_();

  ScaleMemory memory;
  if (this->storage_.load(&memory))
    this->logic_.restore(memory, millis());

  this->last_sample_ms_ = millis();
  this->raw_sensor_->add_on_state_callback([this](float raw) { this->on_raw_value_(raw); });
}

void DodenaScale::dump_config() {
  const auto &memory = this->logic_.memory();
  ESP_LOGCONFIG(TAG, "DODENA Scale '%s':", this->label_);
  ESP_LOGCONFIG(TAG, "  Calibrated: %s", YESNO(memory.calibrated));
  ESP_LOGCONFIG(TAG, "  Offset: %.0f counts", memory.offset_counts);
  ESP_LOGCONFIG(TAG, "  Factor: %.2f counts/g", memory.counts_per_g);
}

void DodenaScale::on_raw_value_(float raw) {
  if (std::isnan(raw) || std::fabs(raw) >= RAW_LIMIT)
    return;  // Bleiben gültige Werte aus, meldet update() einen Sensorfehler.

  this->last_sample_ms_ = millis();
  if (this->sensor_fault_) {
    this->sensor_fault_ = false;
    this->logic_.clear_samples();
  }

  const ScaleEvent event = this->logic_.process(raw, this->last_sample_ms_);
  const bool disturbed = this->logic_.is_disturbed();
  if (disturbed && !this->disturbed_)
    this->activity_trigger_.trigger();
  this->disturbed_ = disturbed;
  this->handle_event_(event);
}

void DodenaScale::update() {
  if (!this->sensor_fault_ && millis() - this->last_sample_ms_ > SENSOR_TIMEOUT_MS) {
    this->sensor_fault_ = true;
    ESP_LOGW(TAG, "'%s': no valid data from HX711", this->label_);
  }
  this->read_settings_();
  if (this->logic_.take_save_request())
    this->save_();
  this->publish_();
}

void DodenaScale::on_safe_shutdown() {
  if (this->logic_.take_save_request())
    this->save_();
}

void DodenaScale::set_bottles(float bottles) {
  this->logic_.set_bottles(static_cast<uint8_t>(std::lround(std::fmax(0.0f, bottles))));
}

void DodenaScale::read_settings_() {
  auto &settings = this->logic_.settings;
  settings.bottle_tare_g = setting(this->bottle_tare_, 30.0f, settings.bottle_tare_g);
  settings.density_g_per_ml = setting(this->density_, 0.5f, settings.density_g_per_ml);
  settings.max_stock_ml = setting(this->max_stock_, 100.0f, settings.max_stock_ml);
  settings.reorder_percent = setting(this->reorder_level_, 0.0f, settings.reorder_percent);
  settings.default_dose_ml = setting(this->default_dose_, 5.0f, settings.default_dose_ml);
}

void DodenaScale::handle_event_(ScaleEvent event) {
  if (event == ScaleEvent::NONE)
    return;
  ESP_LOGI(TAG, "'%s': %s", this->label_, event_text(event));
  if (this->event_sensor_ != nullptr)
    this->event_sensor_->publish_state(event_text(event));
  this->activity_trigger_.trigger();
}

const char *DodenaScale::status_text() const {
  if (this->sensor_fault_)
    return "Sensorfehler";
  switch (this->logic_.state()) {
    case ScaleState::UNCALIBRATED:
      return "Nicht kalibriert";
    case ScaleState::REMOVE_REFERENCE:
      return "Gewicht abnehmen";
    case ScaleState::WAITING:
      return "Messung läuft";
    case ScaleState::READY:
      return "Bereit";
    case ScaleState::REMOVED:
      return "Entnommen";
    case ScaleState::EMPTY:
      return "Leer";
    case ScaleState::OVERLOAD:
      return "Überlast";
  }
  return "";
}

void DodenaScale::update_reorder_() {
  const float percent = this->logic_.fill_percent();
  if (std::isnan(percent)) {
    this->reorder_ = false;
    return;
  }
  const float limit = this->logic_.settings.reorder_percent;
  this->reorder_ = percent < (this->reorder_ ? limit + REORDER_HYSTERESIS_PERCENT : limit);
}

void DodenaScale::publish_() {
  this->update_reorder_();
  const auto &memory = this->logic_.memory();
  const auto state = this->logic_.state();
  const bool stock_known = this->logic_.has_stock();
  bool changed = false;

  changed |= publish_if_changed(this->stock_weight_sensor_, this->logic_.stock_g(), 3.0f);
  changed |= publish_if_changed(this->stock_volume_sensor_, this->logic_.stock_ml(), 3.0f);
  changed |= publish_if_changed(this->fill_level_sensor_, this->logic_.fill_percent(), 0.5f);
  changed |= publish_if_changed(this->remaining_washes_sensor_, this->logic_.remaining_washes(), 1.0f);
  publish_if_changed(this->gross_weight_sensor_, this->sensor_fault_ ? NAN : this->logic_.gross_g(), 3.0f);
  publish_if_changed(this->last_withdrawal_sensor_, memory.withdrawal_count > 0 ? memory.last_withdrawal_ml : NAN, 0.5f);
  publish_if_changed(this->total_consumption_sensor_, memory.total_ml, 0.5f);
  publish_if_changed(this->average_dose_sensor_, this->logic_.dose_ml(), 0.5f);

  if (stock_known) {
    changed |= publish_if_changed(this->bottle_present_sensor_, state == ScaleState::READY);
    changed |= publish_if_changed(this->reorder_sensor_, this->reorder_);
  }
  if (this->status_sensor_ != nullptr &&
      (!this->status_sensor_->has_state() || this->status_sensor_->state != this->status_text())) {
    this->status_sensor_->publish_state(this->status_text());
    changed = true;
  }
  if (changed)
    this->update_trigger_.trigger();
}

void DodenaScale::save_() {
  if (!this->storage_.save(&this->logic_.memory()))
    ESP_LOGW(TAG, "'%s': saving failed", this->label_);
}

}  // namespace esphome::dodena_scale
