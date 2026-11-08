// Część 2 laboratorium: czas szyfrowania i deszyfrowania dla wiadomości
// o rosnącej wielkości.
#pragma once

#include "options.hpp"
#include "stats.hpp"

#include <string>
#include <vector>

struct CipherResult {
  std::string algorithm; // np. "AES-128-GCM"
  std::string family;    // "AES", "3DES", "RSA"
  std::string mode;      // np. "GCM"
  int key_bits = 0;
  std::size_t size_bytes = 0; // rozmiar wiadomości
  std::size_t warmup = 0;     // liczba pominiętych pomiarów rozgrzewkowych
  Stats encrypt, decrypt;
  std::vector<double> encrypt_samples_ns, decrypt_samples_ns;
};

std::vector<CipherResult> run_cipher_benchmark(const Options &opt);
