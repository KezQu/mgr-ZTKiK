// Część 1 laboratorium: czas generowania kluczy dla rosnącej liczby
// użytkowników (serie 1, 10, 100, ... kluczy).
#pragma once

#include "options.hpp"
#include "stats.hpp"

#include <string>
#include <vector>

struct KeygenResult {
  std::string algorithm; // np. "RSA-2048"
  std::string family;    // "RSA", "AES", "3DES"
  int key_bits = 0;
  std::size_t count = 0;     // liczba kluczy w serii
  double series_wall_ns = 0; // łączny czas wygenerowania całej serii
  Stats per_key;             // statystyki czasu pojedynczego klucza
};

std::vector<KeygenResult> run_keygen_benchmark(const Options &opt);
