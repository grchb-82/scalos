#pragma once

#include <cmath>

#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/number/number.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/core/automation.h"
#include "esphome/core/component.h"
#include "esphome/core/preferences.h"

#include "scale_logic.h"

namespace esphome::dodena_scale {

// Verbindet die Messlogik einer Wägeplattform mit ESPHome-Sensoren, Einstellungen und Speicher.
class DodenaScale : public PollingComponent {
 public:
  void setup() override;
  void update() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }
  void on_safe_shutdown() override;

  // Konfiguration
  void set_storage_key(const char *key) { this->storage_key_ = key; }
  void set_label(const char *label) { this->label_ = label; }
  void set_raw_sensor(sensor::Sensor *raw) { this->raw_sensor_ = raw; }
  void set_bottle_tare(number::Number *number) { this->bottle_tare_ = number; }
  void set_density(number::Number *number) { this->density_ = number; }
  void set_max_stock(number::Number *number) { this->max_stock_ = number; }
  void set_reorder_level(number::Number *number) { this->reorder_level_ = number; }
  void set_default_dose(number::Number *number) { this->default_dose_ = number; }
  void set_bottle_slots(uint8_t slots) { this->logic_.limits.bottle_slots = slots; }
  void set_bottle_volume(float ml) { this->logic_.limits.bottle_volume_ml = ml; }
  void set_max_withdrawal(float grams) { this->logic_.limits.max_withdrawal_g = grams; }
  void set_max_load(float grams) { this->logic_.limits.max_load_g = grams; }
  void set_removal_timeout(uint32_t ms) { this->logic_.limits.removal_timeout_ms = ms; }

  // Ausgaben
  void set_stock_weight_sensor(sensor::Sensor *s) { this->stock_weight_sensor_ = s; }
  void set_stock_volume_sensor(sensor::Sensor *s) { this->stock_volume_sensor_ = s; }
  void set_fill_level_sensor(sensor::Sensor *s) { this->fill_level_sensor_ = s; }
  void set_gross_weight_sensor(sensor::Sensor *s) { this->gross_weight_sensor_ = s; }
  void set_last_withdrawal_sensor(sensor::Sensor *s) { this->last_withdrawal_sensor_ = s; }
  void set_total_consumption_sensor(sensor::Sensor *s) { this->total_consumption_sensor_ = s; }
  void set_average_dose_sensor(sensor::Sensor *s) { this->average_dose_sensor_ = s; }
  void set_remaining_washes_sensor(sensor::Sensor *s) { this->remaining_washes_sensor_ = s; }
  void set_bottle_present_sensor(binary_sensor::BinarySensor *s) { this->bottle_present_sensor_ = s; }
  void set_reorder_sensor(binary_sensor::BinarySensor *s) { this->reorder_sensor_ = s; }
  void set_status_sensor(text_sensor::TextSensor *s) { this->status_sensor_ = s; }
  void set_event_sensor(text_sensor::TextSensor *s) { this->event_sensor_ = s; }
  Trigger<> *get_update_trigger() { return &this->update_trigger_; }
  Trigger<> *get_activity_trigger() { return &this->activity_trigger_; }

  // Bedienung
  void tare() { this->handle_event_(this->logic_.tare()); }
  void calibrate(float reference_weight_g) { this->handle_event_(this->logic_.calibrate(reference_weight_g)); }
  void adopt_current_weight() { this->handle_event_(this->logic_.adopt_current_weight()); }
  void set_bottles(float bottles);

  // Anzeige
  const char *label() const { return this->label_; }
  const char *status_text() const;
  float bottles() const { return this->logic_.memory().bottles; }
  float fill_percent() const { return this->logic_.fill_percent(); }
  float stock_ml() const { return this->logic_.stock_ml(); }
  float remaining_washes() const { return this->logic_.remaining_washes(); }
  bool has_stock() const { return this->logic_.has_stock(); }
  bool is_ready() const { return !this->has_fault() && this->logic_.state() == dodena::ScaleState::READY; }
  bool has_fault() const { return this->sensor_fault_; }
  bool needs_reorder() const { return this->reorder_; }

 protected:
  void on_raw_value_(float raw);
  void read_settings_();
  void handle_event_(dodena::ScaleEvent event);
  void update_reorder_();
  void publish_();
  void save_();

  dodena::ScaleLogic logic_;
  ESPPreferenceObject storage_;
  const char *storage_key_{""};
  const char *label_{""};
  uint32_t last_sample_ms_{0};
  bool sensor_fault_{false};
  bool disturbed_{false};
  bool reorder_{false};

  sensor::Sensor *raw_sensor_{nullptr};
  number::Number *bottle_tare_{nullptr};
  number::Number *density_{nullptr};
  number::Number *max_stock_{nullptr};
  number::Number *reorder_level_{nullptr};
  number::Number *default_dose_{nullptr};

  sensor::Sensor *stock_weight_sensor_{nullptr};
  sensor::Sensor *stock_volume_sensor_{nullptr};
  sensor::Sensor *fill_level_sensor_{nullptr};
  sensor::Sensor *gross_weight_sensor_{nullptr};
  sensor::Sensor *last_withdrawal_sensor_{nullptr};
  sensor::Sensor *total_consumption_sensor_{nullptr};
  sensor::Sensor *average_dose_sensor_{nullptr};
  sensor::Sensor *remaining_washes_sensor_{nullptr};
  binary_sensor::BinarySensor *bottle_present_sensor_{nullptr};
  binary_sensor::BinarySensor *reorder_sensor_{nullptr};
  text_sensor::TextSensor *status_sensor_{nullptr};
  text_sensor::TextSensor *event_sensor_{nullptr};
  Trigger<> update_trigger_;
  Trigger<> activity_trigger_;
};

}  // namespace esphome::dodena_scale
