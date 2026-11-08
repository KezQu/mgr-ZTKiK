// Wspólny interfejs szyfrów (AES-GCM, 3DES-CBC, RSA-OAEP) używany przez
// benchmark szyfrowania. Każda implementacja przechowuje własny klucz.
#pragma once

#include "openssl_utils.hpp"

#include <cstddef>
#include <limits>
#include <string>

class Cipher {
public:
  virtual ~Cipher() = default;

  virtual std::string name() const = 0;   // np. "AES-128-GCM"
  virtual std::string family() const = 0; // "AES", "3DES", "RSA"
  virtual std::string mode() const = 0;   // np. "GCM", "OAEP/SHA-256"
  virtual int key_bits() const = 0;

  // Długość wektora inicjującego (0 = szyfr nie używa IV).
  virtual std::size_t iv_size() const { return 0; }

  // Maksymalna długość wiadomości możliwa do zaszyfrowania jednym wywołaniem.
  virtual std::size_t max_plaintext_size() const {
    return std::numeric_limits<std::size_t>::max();
  }

  // Wymagana pojemność bufora wyjściowego dla wiadomości o danym rozmiarze
  // (wystarcza zarówno dla szyfrogramu, jak i odszyfrowanego tekstu).
  virtual std::size_t buffer_size(std::size_t plaintext_size) const = 0;

  // Operacje zapisują wynik do `out` (out.size = długość wyniku).
  // Rzucają wyjątek przy błędzie (np. niepoprawny znacznik GCM lub padding).
  virtual void encrypt(const Bytes &iv, const Bytes &plaintext,
                       Buffer &out) = 0;
  virtual void decrypt(const Bytes &iv, const Buffer &ciphertext,
                       Buffer &out) = 0;
};
