// Opcje wiersza poleceń programu.
#pragma once

#include <cstddef>
#include <string>

struct Options {
  std::string out = "results.json";
  std::size_t reps = 30;  // liczba mierzonych powtórzeń na rozmiar danych
  std::size_t warmup = 2; // liczba pomijanych powtórzeń rozgrzewkowych
  std::size_t max_keys_sym = 1000000;
  std::size_t max_keys_rsa2048 = 1000;
  std::size_t max_keys_rsa3072 = 1000;
  std::size_t max_keys_rsa4096 = 1000;
  bool skip_keygen = false;
  bool skip_cipher = false;

  std::size_t max_keys_rsa(int bits) const;
};

void print_usage();

// Rzuca std::runtime_error przy nieznanej opcji; kończy program dla --help.
Options parse_args(int argc, char **argv);
