#pragma once

// In Home Assistant registrierte Beacons und ihre Signalstärke in der laufenden Suche.
// Die Integration sendet die vollständige Liste als "id=AABBCCDDEEFF;id=I0123456789ABCDEF;...":
// eine MAC-Adresse, "I" und der Schlüssel eines iBeacons (siehe ibeacon_key) oder nur "P" für ein
// iPhone, das mithilfe von phone_keys.h erkannt wird.
// Jedes andere Gerät wird ignoriert, also weder gespeichert noch geloggt oder gemeldet.
// Format und Schlüssel müssen zu beacons.py der Integration passen. Nur aus der Hauptschleife aufrufen.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace akudiko_beacon {
constexpr size_t max_beacons = 10;
constexpr size_t id_length = 4;
constexpr size_t mac_length = 12;
constexpr size_t ibeacon_key_length = 16;
constexpr size_t ibeacon_payload_length = 20;  // UUID, Major und Minor

enum class Kind { mac, ibeacon, phone };

struct Beacon {
  std::string id;
  Kind kind{Kind::mac};
  uint64_t key{0};  // MAC-Adresse oder iBeacon-Schlüssel, 0 bei einem iPhone
  int32_t scan_sum{0};
  uint32_t scan_count{0};
};

inline int hex_digit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

// FNV-1a über UUID, Major und Minor, wie sie gesendet werden.
inline uint64_t ibeacon_key(const uint8_t *payload) {
  uint64_t hash = 0xCBF29CE484222325ULL;
  for (size_t i = 0; i < ibeacon_payload_length; ++i) hash = (hash ^ payload[i]) * 0x100000001B3ULL;
  return hash;
}

class Registry {
 public:
  // Ersetzt die ganze Liste. Eine fehlerhafte Liste leert sie, damit ein widerrufener
  // Beacon nie durch einen Übertragungsfehler aktiv bleibt.
  bool configure(const std::string &list) {
    clear();
    size_t position = 0;
    while (position < list.size()) {
      const size_t end = std::min(list.find(';', position), list.size());
      if (!add(list.substr(position, end - position))) {
        clear();
        return false;
      }
      position = end + 1;
    }
    return true;
  }
  void clear() {
    count_ = 0;
    beacons_ = {};
  }
  bool empty() const { return count_ == 0; }
  size_t size() const { return count_; }
  std::vector<std::string> phones() const {
    std::vector<std::string> ids;
    for (size_t i = 0; i < count_; ++i)
      if (beacons_[i].kind == Kind::phone) ids.push_back(beacons_[i].id);
    return ids;
  }

  void begin_scan() {
    for (auto &beacon : beacons_) {
      beacon.scan_sum = 0;
      beacon.scan_count = 0;
    }
  }
  void sample(uint64_t address, int rssi) {
    record([&](const Beacon &beacon) { return beacon.kind == Kind::mac && beacon.key == address; }, rssi);
  }
  void sample_phone(const std::string &id, int rssi) {
    record([&](const Beacon &beacon) { return beacon.kind == Kind::phone && beacon.id == id; }, rssi);
  }
  // Apple-Herstellerdaten ohne Firmenkennung: 02 15, UUID, Major, Minor, Sendeleistung.
  void sample_manufacturer_data(const uint8_t *data, size_t size, int rssi) {
    if (data == nullptr || size < 2 + ibeacon_payload_length || data[0] != 0x02 || data[1] != 0x15) return;
    const uint64_t key = ibeacon_key(data + 2);
    record([&](const Beacon &beacon) { return beacon.kind == Kind::ibeacon && beacon.key == key; }, rssi);
  }
  // Liefert "Nummer|id=-67.3;id=-71.0" oder einen leeren Text, wenn kein registrierter Beacon
  // empfangen wurde. Die laufende Nummer macht gleiche Messwerte unterscheidbar.
  std::string finish_scan() {
    std::string values;
    for (size_t i = 0; i < count_; ++i) {
      const auto &beacon = beacons_[i];
      if (beacon.scan_count == 0) continue;
      char entry[24];
      std::snprintf(entry, sizeof(entry), "%s%s=%.1f", values.empty() ? "" : ";", beacon.id.c_str(),
                    float(beacon.scan_sum) / float(beacon.scan_count));
      values += entry;
    }
    begin_scan();
    if (values.empty()) return {};
    sequence_ = (sequence_ + 1) % 1000;
    return std::to_string(sequence_) + "|" + values;
  }

 private:
  template<class Match> void record(const Match &match, int rssi) {
    if (rssi < -127 || rssi > 0) return;
    for (size_t i = 0; i < count_; ++i) {
      if (!match(beacons_[i])) continue;
      beacons_[i].scan_sum += rssi;
      ++beacons_[i].scan_count;
      return;
    }
  }
  bool add(const std::string &entry) {
    if (count_ == max_beacons || entry.size() < id_length + 2 || entry[id_length] != '=') return false;
    const char mark = entry[id_length + 1];
    const Kind kind = mark == 'I' ? Kind::ibeacon : mark == 'P' ? Kind::phone : Kind::mac;
    const size_t start = id_length + (kind == Kind::mac ? 1 : 2);
    const size_t length = kind == Kind::mac ? mac_length : kind == Kind::ibeacon ? ibeacon_key_length : 0;
    if (entry.size() - start != length) return false;
    uint64_t key = 0;
    for (size_t i = start; i < entry.size(); ++i) {
      const int digit = hex_digit(entry[i]);
      if (digit < 0) return false;
      key = (key << 4) | uint64_t(digit);
    }
    if (key == 0 && kind != Kind::phone) return false;
    beacons_[count_].id = entry.substr(0, id_length);
    beacons_[count_].kind = kind;
    beacons_[count_].key = key;
    ++count_;
    return true;
  }

  std::array<Beacon, max_beacons> beacons_{};
  size_t count_{0};
  uint32_t sequence_{0};
};

inline Registry registry;
}  // namespace akudiko_beacon
