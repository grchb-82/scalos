#include "scale_logic.h"

#include <algorithm>
#include <cmath>

namespace dodena {

namespace {

// Typischer Wert einer 10-kg-Wägezelle am HX711. Dient vor der Kalibrierung nur der Stabilitätsprüfung.
constexpr float NOMINAL_COUNTS_PER_G = 420.0f;
// Außerhalb dieses Bereichs lag kein passendes Referenzgewicht auf oder die Zelle ist falsch angeschlossen.
constexpr float MIN_COUNTS_PER_G = 50.0f;
constexpr float MAX_COUNTS_PER_G = 5000.0f;
// Erst eine Laständerung dieses Anteils des Leergewichts gilt als bewegte Flasche.
constexpr float BOTTLE_THRESHOLD_FACTOR = 0.7f;
constexpr float EMPTY_PLATFORM_FACTOR = 0.5f;
// Schleichende Änderungen werden erst ab dieser Größe gespeichert, um den Flash zu schonen.
constexpr float DRIFT_SAVE_STEP_G = 10.0f;
// So lange muss zusätzliche Last ruhig aufliegen, damit Druck auf die Flaschen nicht mitzählt.
constexpr uint32_t ADDITION_CONFIRM_MS = 20000;
constexpr float AVERAGE_WEIGHTING = 0.2f;
constexpr uint16_t WITHDRAWALS_FOR_AVERAGE = 3;

}  // namespace

// ---------- Speicher ----------

void ScaleLogic::restore(const ScaleMemory &memory, uint32_t now_ms) {
  this->memory_ = memory;
  // Ohne offene Entnahme zählt ein geändertes Gewicht nach dem Neustart nicht als Verbrauch.
  if (!this->memory_.removed)
    this->memory_.lowest_g = this->memory_.reference_g;
  this->saved_reference_g_ = this->memory_.reference_g;
  this->removed_since_ms_ = now_ms;
  this->clear_samples();
}

bool ScaleLogic::take_save_request() {
  if (!this->save_requested_)
    return false;
  this->save_requested_ = false;
  this->saved_reference_g_ = this->memory_.reference_g;
  return true;
}

// ---------- Messwerte ----------

void ScaleLogic::clear_samples() {
  this->sample_count_ = 0;
  this->next_sample_ = 0;
  this->overload_ = false;
  this->addition_pending_ = false;
}

ScaleEvent ScaleLogic::process(float raw_counts, uint32_t now_ms) {
  this->samples_[this->next_sample_] = raw_counts;
  this->next_sample_ = (this->next_sample_ + 1) % WINDOW;
  this->sample_count_ = std::min(this->sample_count_ + 1, WINDOW);
  this->newest_counts_ = raw_counts;

  if (!this->window_full_() || !this->memory_.calibrated)
    return ScaleEvent::NONE;

  const float newest_g = this->to_grams_(raw_counts);
  this->overload_ = newest_g > this->limits.max_load_g;
  if (this->overload_)
    return ScaleEvent::NONE;

  if (this->memory_.has_reference && !this->memory_.reference_weight_present)
    this->memory_.lowest_g = std::min(this->memory_.lowest_g, newest_g);

  if (!this->is_stable_()) {
    this->addition_pending_ = false;
    return ScaleEvent::NONE;
  }
  return this->evaluate_(this->to_grams_(this->mean_counts_()), now_ms);
}

bool ScaleLogic::is_stable_() const {
  if (!this->window_full_())
    return false;
  const auto [lowest, highest] = std::minmax_element(this->samples_.begin(), this->samples_.end());
  return (*highest - *lowest) <= this->limits.stable_band_g * std::fabs(this->effective_counts_per_g_());
}

float ScaleLogic::mean_counts_() const {
  // double, weil Rohwerte bis 2^23 in der Summe sonst an Genauigkeit verlieren.
  double sum = 0.0;
  for (float sample : this->samples_)
    sum += sample;
  return static_cast<float>(sum / WINDOW);
}

float ScaleLogic::effective_counts_per_g_() const {
  return this->memory_.calibrated ? this->memory_.counts_per_g : NOMINAL_COUNTS_PER_G;
}

float ScaleLogic::to_grams_(float counts) const {
  return (counts - this->memory_.offset_counts) / this->effective_counts_per_g_();
}

// ---------- Erkennung ----------

float ScaleLogic::bottle_threshold_g_() const { return BOTTLE_THRESHOLD_FACTOR * this->settings.bottle_tare_g; }

ScaleEvent ScaleLogic::evaluate_(float gross, uint32_t now_ms) {
  auto &memory = this->memory_;

  if (memory.reference_weight_present) {
    if (std::fabs(gross) < this->bottle_threshold_g_()) {
      memory.reference_weight_present = false;
      this->start_empty_();
    }
    return ScaleEvent::NONE;
  }

  if (!memory.has_reference) {
    memory.has_reference = true;
    memory.bottles = this->estimate_bottles_(gross);
    this->set_reference_(gross);
    this->save_requested_ = true;
    return ScaleEvent::NONE;
  }

  const bool was_lifted = memory.reference_g - memory.lowest_g >= this->bottle_threshold_g_();
  if (was_lifted)
    return this->evaluate_after_lift_(gross, now_ms);

  if (gross - memory.reference_g >= this->bottle_threshold_g_()) {
    if (!this->addition_pending_) {
      this->addition_pending_ = true;
      this->addition_since_ms_ = now_ms;
    }
    if (now_ms - this->addition_since_ms_ < ADDITION_CONFIRM_MS)
      return ScaleEvent::NONE;
    const uint8_t counted = std::min<uint8_t>(memory.bottles + 1, this->limits.bottle_slots);
    memory.bottles = std::max(counted, this->estimate_bottles_(gross));
    this->set_reference_(gross);
    this->save_requested_ = true;
    return ScaleEvent::BOTTLE_ADDED;
  }

  // Keine Flasche wurde bewegt: Drift stillschweigend übernehmen.
  this->set_reference_(gross);
  if (std::fabs(gross - this->saved_reference_g_) >= DRIFT_SAVE_STEP_G)
    this->save_requested_ = true;
  return ScaleEvent::NONE;
}

ScaleEvent ScaleLogic::evaluate_after_lift_(float gross, uint32_t now_ms) {
  auto &memory = this->memory_;
  const bool returned = gross - memory.lowest_g >= this->bottle_threshold_g_();
  const float difference = memory.reference_g - gross;

  // Nicht oder nur teilweise zurückgestellt: letzten gültigen Bestand halten.
  if (!returned || difference > this->limits.max_withdrawal_g)
    return this->hold_removed_(gross, now_ms);

  ScaleEvent event = ScaleEvent::NONE;
  if (difference >= this->limits.min_withdrawal_g) {
    this->book_withdrawal_(difference);
    event = ScaleEvent::WITHDRAWAL;
  } else if (-difference >= this->limits.min_refill_g) {
    event = ScaleEvent::REFILL;
  }
  memory.removed = false;
  memory.bottles = std::max(memory.bottles, this->estimate_bottles_(gross));
  this->set_reference_(gross);
  this->save_requested_ = true;
  return event;
}

ScaleEvent ScaleLogic::hold_removed_(float gross, uint32_t now_ms) {
  if (!this->memory_.removed) {
    this->memory_.removed = true;
    this->removed_since_ms_ = now_ms;
    this->save_requested_ = true;
    return ScaleEvent::NONE;
  }
  if (now_ms - this->removed_since_ms_ < this->limits.removal_timeout_ms)
    return ScaleEvent::NONE;
  return this->accept_removal_(gross);
}

ScaleEvent ScaleLogic::accept_removal_(float gross) {
  auto &memory = this->memory_;
  const float content_before = this->stock_g();
  const bool one_left = gross >= EMPTY_PLATFORM_FACTOR * this->settings.bottle_tare_g;
  const uint8_t remaining = memory.bottles > 1 ? memory.bottles - 1 : 1;
  memory.bottles = one_left ? std::max(remaining, this->estimate_bottles_(gross)) : 0;
  memory.removed = false;
  this->set_reference_(gross);
  this->save_requested_ = true;

  // Eine entsorgte Flasche mit kleinem Rest: Der Rest wurde aufgebraucht.
  const float used = content_before - this->stock_g();
  if (used >= this->limits.min_withdrawal_g && used <= this->limits.max_withdrawal_g)
    this->book_withdrawal_(used);
  return ScaleEvent::BOTTLE_GONE;
}

uint8_t ScaleLogic::estimate_bottles_(float gross) const {
  const float tare = this->settings.bottle_tare_g;
  if (gross < EMPTY_PLATFORM_FACTOR * tare)
    return 0;
  const float full_bottle = tare + this->limits.bottle_volume_ml * this->settings.density_g_per_ml;
  // 10 % Zuschlag, damit eine randvolle Flasche nicht als zwei gezählt wird.
  const int needed = static_cast<int>(std::ceil(gross / (1.1f * full_bottle)));
  return static_cast<uint8_t>(std::clamp<int>(needed, 1, this->limits.bottle_slots));
}

void ScaleLogic::set_reference_(float gross) {
  this->memory_.reference_g = gross;
  this->memory_.lowest_g = gross;
  this->addition_pending_ = false;
}

void ScaleLogic::start_empty_() {
  this->memory_.has_reference = true;
  this->memory_.removed = false;
  this->memory_.bottles = 0;
  this->set_reference_(0.0f);
  this->save_requested_ = true;
}

void ScaleLogic::book_withdrawal_(float grams) {
  auto &memory = this->memory_;
  const float ml = grams / this->settings.density_g_per_ml;
  memory.last_withdrawal_ml = ml;
  memory.total_ml += ml;
  memory.average_dose_ml = memory.withdrawal_count == 0
                               ? ml
                               : memory.average_dose_ml + AVERAGE_WEIGHTING * (ml - memory.average_dose_ml);
  if (memory.withdrawal_count < UINT16_MAX)
    memory.withdrawal_count++;
}

// ---------- Bedienung ----------

ScaleEvent ScaleLogic::tare() {
  if (!this->is_stable_())
    return ScaleEvent::TARE_REJECTED;
  this->memory_.offset_counts = this->mean_counts_();
  this->memory_.has_offset = true;
  this->memory_.reference_weight_present = false;
  if (this->memory_.calibrated)
    this->start_empty_();
  this->save_requested_ = true;
  return ScaleEvent::TARED;
}

ScaleEvent ScaleLogic::calibrate(float reference_weight_g) {
  if (!this->memory_.has_offset || !this->is_stable_() || !(reference_weight_g > 0.0f))
    return ScaleEvent::CALIBRATION_REJECTED;
  const float counts_per_g = (this->mean_counts_() - this->memory_.offset_counts) / reference_weight_g;
  const float magnitude = std::fabs(counts_per_g);
  if (!(magnitude >= MIN_COUNTS_PER_G && magnitude <= MAX_COUNTS_PER_G))
    return ScaleEvent::CALIBRATION_REJECTED;

  this->memory_.counts_per_g = counts_per_g;  // negativ bei vertauschten Signaladern, das ist zulässig
  this->memory_.calibrated = true;
  this->start_empty_();
  this->memory_.reference_weight_present = true;
  return ScaleEvent::CALIBRATED;
}

ScaleEvent ScaleLogic::adopt_current_weight() {
  if (!this->has_stock() || this->memory_.reference_weight_present || this->overload_ || !this->is_stable_())
    return ScaleEvent::ADOPT_REJECTED;
  if (!this->memory_.removed)
    return ScaleEvent::NONE;  // Bestand entspricht bereits dem aktuellen Gewicht
  return this->accept_removal_(this->to_grams_(this->mean_counts_()));
}

void ScaleLogic::set_bottles(uint8_t bottles) {
  this->memory_.bottles = std::min(bottles, this->limits.bottle_slots);
  this->save_requested_ = true;
}

// ---------- Auswertung ----------

ScaleState ScaleLogic::state() const {
  if (!this->memory_.calibrated)
    return ScaleState::UNCALIBRATED;
  if (this->overload_)
    return ScaleState::OVERLOAD;
  if (this->memory_.reference_weight_present)
    return ScaleState::REMOVE_REFERENCE;
  if (!this->memory_.has_reference)
    return ScaleState::WAITING;
  if (this->memory_.removed)
    return ScaleState::REMOVED;
  return this->memory_.bottles == 0 ? ScaleState::EMPTY : ScaleState::READY;
}

bool ScaleLogic::is_disturbed() const {
  return this->has_stock() && this->window_full_() &&
         std::fabs(this->gross_g() - this->memory_.reference_g) >= this->bottle_threshold_g_();
}

float ScaleLogic::gross_g() const {
  return this->memory_.calibrated && this->window_full_() ? this->to_grams_(this->newest_counts_) : NAN;
}

float ScaleLogic::content_g_(float gross, uint8_t bottles) const {
  return bottles == 0 ? 0.0f : std::max(0.0f, gross - bottles * this->settings.bottle_tare_g);
}

float ScaleLogic::stock_g() const {
  return this->has_stock() ? this->content_g_(this->memory_.reference_g, this->memory_.bottles) : NAN;
}

float ScaleLogic::stock_ml() const { return this->stock_g() / this->settings.density_g_per_ml; }

float ScaleLogic::fill_percent() const {
  const float percent = 100.0f * this->stock_ml() / this->settings.max_stock_ml;
  return std::isnan(percent) ? NAN : std::clamp(percent, 0.0f, 100.0f);
}

float ScaleLogic::dose_ml() const {
  return this->memory_.withdrawal_count >= WITHDRAWALS_FOR_AVERAGE ? this->memory_.average_dose_ml
                                                                   : this->settings.default_dose_ml;
}

float ScaleLogic::remaining_washes() const { return std::floor(this->stock_ml() / this->dose_ml()); }

}  // namespace dodena
