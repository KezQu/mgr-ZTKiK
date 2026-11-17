// Wspólny interfejs badanych funkcji skrótu. Wszystkie zwracają 256 bitów,
// dzięki czemu testy statystyczne operują na tym samym typie danych.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

constexpr std::size_t DIGEST_BYTES = 32;
constexpr std::size_t DIGEST_BITS = DIGEST_BYTES * 8;

using Bytes = std::vector<std::uint8_t>;
using Digest = std::array<std::uint8_t, DIGEST_BYTES>;

class HashFunction {
public:
  virtual ~HashFunction() = default;

  virtual std::string name() const = 0;
  virtual std::string implementation() const = 0;
  // Funkcje kontrolne (niekryptograficzne) służą wyłącznie do pokazania,
  // jak wyglądają wyniki testów dla funkcji o złych własnościach.
  virtual bool is_cryptographic() const { return true; }

  virtual void hash(const std::uint8_t *in, std::size_t len,
                    std::uint8_t *out) = 0;

  Digest hash(const Bytes &msg) {
    Digest d;
    hash(msg.data(), msg.size(), d.data());
    return d;
  }
};

using HashPtr = std::unique_ptr<HashFunction>;

// SHA-256, SHA3-256, Ascon-Hash256 oraz opcjonalnie funkcja kontrolna.
std::vector<HashPtr> make_hash_functions(bool with_control);

// Sprawdza implementacje na znanych wektorach testowych (FIPS 180-4,
// FIPS 202, NIST SP 800-232). Rzuca std::runtime_error przy niezgodności.
void self_test(const std::vector<HashPtr> &hashes);
