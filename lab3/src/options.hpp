// Opcje wiersza poleceń programu.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct Options {
  std::string out = "results.json";
  std::size_t msg_len = 64;         // długość wiadomości w zestawach danych [B]
  std::size_t avalanche = 2000;     // liczba wiadomości bazowych w teście HD
  std::size_t samples = 200000;     // liczność zbiorów random i counter
  std::size_t reps = 30;            // liczba pomiarów czasu na rozmiar
  std::uint64_t seed = 20261115;    // ziarno generatora danych losowych
  bool control = true;              // dołącz funkcję kontrolną XOR-fold
  bool skip_timing = false;
  std::vector<std::size_t> sizes = {16,    64,    256,   1024,
                                    4096,  16384, 65536, 1048576};
};

void print_usage();

// Rzuca std::runtime_error przy nieznanej opcji; kończy program dla --help.
Options parse_args(int argc, char **argv);
