#pragma once

// Kryptografie für iPhones mit der PSA-Schnittstelle von ESP-IDF.
#include <psa/crypto.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "phone_keys.h"

#if !defined(PSA_WANT_ALG_ECB_NO_PADDING) || !defined(PSA_WANT_ALG_GCM) || !defined(PSA_WANT_ALG_ECDH) || \
    !defined(PSA_WANT_ALG_SHA_256) || !defined(PSA_WANT_ECC_SECP_R1_256) || !defined(PSA_WANT_KEY_TYPE_ECC_KEY_PAIR_GENERATE)
#error "Der Kryptobibliothek fehlt eine benötigte Funktion"
#endif

namespace akudiko_phone {
// AES-128 für einzelne Blöcke. Den Schlüssel verwahrt die Kryptobibliothek.
class BlockCipher {
 public:
  bool load(const uint8_t *key) {
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_ENCRYPT);
    psa_set_key_algorithm(&attributes, PSA_ALG_ECB_NO_PADDING);
    psa_set_key_type(&attributes, PSA_KEY_TYPE_AES);
    return psa_crypto_init() == PSA_SUCCESS && psa_import_key(&attributes, key, key_size, &key_) == PSA_SUCCESS;
  }
  bool encrypt(const uint8_t *in, uint8_t *out) {
    size_t written = 0;
    return psa_cipher_encrypt(key_, PSA_ALG_ECB_NO_PADDING, in, key_size, out, key_size, &written) == PSA_SUCCESS &&
           written == key_size;
  }
  void drop() {
    psa_destroy_key(key_);
    key_ = PSA_KEY_ID_NULL;
  }

 private:
  psa_key_id_t key_{PSA_KEY_ID_NULL};
};

// Öffnet Nachrichten, die die Integration für genau diesen Anker versiegelt hat (sealing.py).
// Aufbau: öffentlicher Schlüssel des Absenders, dann der mit AES-128-GCM verschlüsselte Inhalt samt Prüfsumme.
class SealedBox {
 public:
  static constexpr size_t point_size = 65;  // P-256, unkomprimiert
  static constexpr size_t tag_size = 16;
  using Point = std::array<uint8_t, point_size>;

  // Neues Schlüsselpaar, einmal je Start. Der private Schlüssel verlässt die Kryptobibliothek nicht.
  bool begin() {
    if (ready()) return true;
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_DERIVE);
    psa_set_key_algorithm(&attributes, PSA_ALG_ECDH);
    psa_set_key_type(&attributes, PSA_KEY_TYPE_ECC_KEY_PAIR(PSA_ECC_FAMILY_SECP_R1));
    psa_set_key_bits(&attributes, 256);
    if (psa_crypto_init() != PSA_SUCCESS || psa_generate_key(&attributes, &key_) != PSA_SUCCESS) return false;
    size_t size = 0;
    if (psa_export_public_key(key_, public_.data(), public_.size(), &size) == PSA_SUCCESS && size == point_size) return true;
    psa_destroy_key(key_);
    key_ = PSA_KEY_ID_NULL;
    return false;
  }
  bool ready() const { return key_ != PSA_KEY_ID_NULL; }
  const Point &public_key() const { return public_; }

  // Leer, wenn die Nachricht verändert wurde oder nicht für diesen Anker bestimmt ist.
  std::vector<uint8_t> open(const std::string &version, const std::vector<uint8_t> &message) {
    if (!ready() || message.size() <= point_size + tag_size) return {};
    std::array<uint8_t, 32 + 2 * point_size> secret{};
    std::array<uint8_t, 32> digest{};
    size_t size = 0;
    psa_key_id_t key = PSA_KEY_ID_NULL;
    std::copy_n(message.begin(), point_size, secret.begin() + 32);
    std::copy(public_.begin(), public_.end(), secret.begin() + 32 + point_size);
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_DECRYPT);
    psa_set_key_algorithm(&attributes, PSA_ALG_GCM);
    psa_set_key_type(&attributes, PSA_KEY_TYPE_AES);
    const bool agreed =
        psa_raw_key_agreement(PSA_ALG_ECDH, key_, message.data(), point_size, secret.data(), 32, &size) == PSA_SUCCESS &&
        size == 32 &&
        psa_hash_compute(PSA_ALG_SHA_256, secret.data(), secret.size(), digest.data(), digest.size(), &size) == PSA_SUCCESS &&
        psa_import_key(&attributes, digest.data(), 16, &key) == PSA_SUCCESS;
    mbedtls_platform_zeroize(secret.data(), secret.size());
    mbedtls_platform_zeroize(digest.data(), digest.size());
    if (!agreed) return {};
    // Jede Nachricht hat einen eigenen Schlüssel, deshalb darf die Nonce gleich bleiben.
    const std::array<uint8_t, 12> nonce{};
    std::vector<uint8_t> content(message.size() - point_size - tag_size);
    const bool genuine =
        psa_aead_decrypt(key, PSA_ALG_GCM, nonce.data(), nonce.size(), reinterpret_cast<const uint8_t *>(version.data()),
                         version.size(), message.data() + point_size, message.size() - point_size, content.data(),
                         content.size(), &size) == PSA_SUCCESS;
    psa_destroy_key(key);
    return genuine && size == content.size() ? content : std::vector<uint8_t>{};
  }

 private:
  psa_key_id_t key_{PSA_KEY_ID_NULL};
  Point public_{};
};

inline Keys<BlockCipher> keys;
inline SealedBox box;
}  // namespace akudiko_phone
