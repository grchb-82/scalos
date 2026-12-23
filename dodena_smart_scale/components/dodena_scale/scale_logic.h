#pragma once

// Messlogik einer Wägeplattform.
// Diese Datei kennt weder ESPHome noch Hardware: Rohwerte rein, Bestand und Ereignisse raus.

#include <array>
#include <cstddef>
#include <cstdint>

namespace dodena {

enum class ScaleState : uint8_t {
  UNCALIBRATED,      // Tarierung oder Kalibrierung fehlt
  REMOVE_REFERENCE,  // Referenzgewicht steht noch auf der Plattform
  WAITING,           // wartet auf das erste stabile Gewicht
  READY,             // Flaschen stehen auf der Plattform
  REMOVED,           // mindestens eine Flasche ist entnommen
  EMPTY,             // Plattform ist dauerhaft leer
  OVERLOAD,          // zulässige Last überschritten
};

enum class ScaleEvent : uint8_t {
  NONE,
  TARED,
  TARE_REJECTED,
  CALIBRATED,
  CALIBRATION_REJECTED,
  WITHDRAWAL,
  REFILL,
  BOTTLE_ADDED,
  BOTTLE_GONE,
  ADOPT_REJECTED,
};

// Einstellungen je Produkt, in Home Assistant änderbar.
struct ScaleSettings {
  float bottle_tare_g{80.0f};
  float density_g_per_ml{1.0f};
  float max_stock_ml{2400.0f};
  float reorder_percent{20.0f};
  float default_dose_ml{50.0f};
};

// Feste Eigenschaften der Station.
struct ScaleLimits {
  uint8_t bottle_slots{2};
  float bottle_volume_ml{1200.0f};
  float stable_band_g{5.0f};
  float min_withdrawal_g{10.0f};
  float max_withdrawal_g{150.0f};
  float min_refill_g{50.0f};
  float max_load_g{10000.0f};
  uint32_t removal_timeout_ms{12UL * 60UL * 60UL * 1000UL};
};

// Dauerhaft gespeicherter Zustand. Änderungen am Aufbau erfordern eine neue Speicherversion.
struct ScaleMemory {
  float offset_counts{0.0f};
  float counts_per_g{0.0f};
  float reference_g{0.0f};  // letztes gültiges Gesamtgewicht
  float lowest_g{0.0f};     // niedrigstes Gewicht seit diesem Stand
  float total_ml{0.0f};
  float last_withdrawal_ml{0.0f};
  float average_dose_ml{0.0f};
  uint16_t withdrawal_count{0};
  uint8_t bottles{0};
  bool has_offset{false};
  bool calibrated{false};
  bool has_reference{false};
  bool removed{false};
  bool reference_weight_present{false};
};

class ScaleLogic {
 public:
  ScaleSettings settings;
  ScaleLimits limits;

  void restore(const ScaleMemory &memory, uint32_t now_ms);
  const ScaleMemory &memory() const { return this->memory_; }

  // Neuer Rohwert des Wägeverstärkers.
  ScaleEvent process(float raw_counts, uint32_t now_ms);
  // Nach einem Sensorausfall alte Messwerte verwerfen.
  void clear_samples();

  // Bedienung
  ScaleEvent tare();
  ScaleEvent calibrate(float reference_weight_g);
  ScaleEvent adopt_current_weight();
  void set_bottles(uint8_t bottles);

  // Auswertung
  ScaleState state() const;
  bool has_stock() const { return this->memory_.calibrated && this->memory_.has_reference; }
  bool is_disturbed() const;
  float gross_g() const;
  float stock_g() const;
  float stock_ml() const;
  float fill_percent() const;
  float dose_ml() const;
  float remaining_washes() const;

  // Liefert einmalig true, wenn der Zustand gespeichert werden soll.
  bool take_save_request();

 protected:
  static constexpr size_t WINDOW = 8;

  bool window_full_() const { return this->sample_count_ >= WINDOW; }
  bool is_stable_() const;
  float mean_counts_() const;
  float effective_counts_per_g_() const;
  float to_grams_(float counts) const;
  float bottle_threshold_g_() const;
  float content_g_(float gross, uint8_t bottles) const;
  uint8_t estimate_bottles_(float gross) const;
  void set_reference_(float gross);
  void start_empty_();
  void book_withdrawal_(float grams);
  ScaleEvent evaluate_(float gross, uint32_t now_ms);
  ScaleEvent evaluate_after_lift_(float gross, uint32_t now_ms);
  ScaleEvent hold_removed_(float gross, uint32_t now_ms);
  ScaleEvent accept_removal_(float gross);

  ScaleMemory memory_;
  std::array<float, WINDOW> samples_{};
  size_t sample_count_{0};
  size_t next_sample_{0};
  float newest_counts_{0.0f};
  float saved_reference_g_{0.0f};
  uint32_t removed_since_ms_{0};
  uint32_t addition_since_ms_{0};
  bool addition_pending_{false};
  bool overload_{false};
  bool save_requested_{false};
};

}  // namespace dodena
