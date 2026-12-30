#pragma once

// Erkennt iPhones. Sie wechseln ihre Bluetooth-Adresse alle paar Minuten; nur mit dem Schlüssel (IRK)
// eines iPhones lassen sich seine Adressen von allen anderen unterscheiden. Die Schlüssel kommen von der
// Integration, stehen nur im Arbeitsspeicher und erscheinen nie in einem Log oder einer Entität.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace akudiko_phone {
constexpr size_t key_size = 16;
constexpr size_t id_length = 4;
constexpr size_t entry_size = id_length + key_size;

// Nur Adressen, deren zwei höchste Bits 01 sind, lassen sich mit einem Schlüssel auflösen.
inline bool resolvable(uint64_t address) { return (address >> 46) == 1; }

// "Cipher" verschlüsselt einen Block mit AES-128: load(key), encrypt(in, out), drop().
// Die untere Hälfte der Adresse ist die verschlüsselte obere Hälfte (Bluetooth-Funktion "ah").
template<class Cipher> bool belongs(Cipher &cipher, uint64_t address) {
  uint8_t plain[key_size]{}, sealed[key_size]{};
  for (int i = 0; i < 3; ++i) plain[13 + i] = uint8_t(address >> (40 - 8 * i));
  if (!cipher.encrypt(plain, sealed)) return false;
  return (uint32_t(sealed[13]) << 16 | uint32_t(sealed[14]) << 8 | sealed[15]) == (address & 0xFFFFFF);
}

template<class Cipher> class Keys {
 public:
  // Kennungen der registrierten iPhones; die Schlüssel aller anderen werden gelöscht.
  void keep(const std::vector<std::string> &ids) {
    wanted_ = ids;
    for (auto &phone : phones_)
      if (!wanted(phone.id)) phone.cipher.drop();
    phones_.erase(std::remove_if(phones_.begin(), phones_.end(), [&](const Phone &phone) { return !wanted(phone.id); }),
                  phones_.end());
  }
  // Vollständige Liste der Integration: Kennung und Schlüssel je iPhone. Nicht registrierte werden übergangen.
  bool load(const std::string &version, const std::vector<uint8_t> &data) {
    if (data.empty() || data.size() % entry_size != 0) return false;
    for (auto &phone : phones_) phone.cipher.drop();
    phones_.clear();
    for (size_t at = 0; at < data.size(); at += entry_size) {
      Phone phone{std::string(data.begin() + at, data.begin() + at + id_length), {}};
      if (wanted(phone.id) && phone.cipher.load(data.data() + at + id_length)) phones_.push_back(phone);
    }
    version_ = version;
    return complete();
  }
  // Meldung an die Integration: Solange Schlüssel fehlen, sendet sie sie erneut.
  std::string state() const { return wanted_.empty() ? "keine" : complete() ? version_ : "fehlen"; }
  // Kennung des registrierten iPhones, das gerade diese Adresse benutzt.
  const std::string *find(uint64_t address) {
    if (!resolvable(address)) return nullptr;
    for (auto &phone : phones_)
      if (belongs(phone.cipher, address)) return &phone.id;
    return nullptr;
  }

 private:
  struct Phone {
    std::string id;
    Cipher cipher;
  };
  bool wanted(const std::string &id) const { return std::find(wanted_.begin(), wanted_.end(), id) != wanted_.end(); }
  bool complete() const { return phones_.size() == wanted_.size(); }

  std::vector<Phone> phones_;
  std::vector<std::string> wanted_;
  std::string version_;
};
}  // namespace akudiko_phone
