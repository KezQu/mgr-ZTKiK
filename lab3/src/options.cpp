#include "options.hpp"

#include <cstdlib>
#include <iostream>
#include <stdexcept>

void print_usage() {
  std::cout
      << "Użycie: ./hashtests [opcje]\n"
         "  --out PLIK       plik wynikowy JSON (domyślnie results.json)\n"
         "  --msg-len N      długość wiadomości w zestawach danych w bajtach "
         "(domyślnie 64)\n"
         "  --avalanche N    liczba wiadomości bazowych w teście odległości "
         "Hamminga (domyślnie 2000)\n"
         "  --samples N      liczba wiadomości w zbiorach random i counter "
         "(domyślnie 200000)\n"
         "  --reps N         liczba pomiarów czasu na rozmiar (domyślnie 30)\n"
         "  --seed N         ziarno generatora danych (domyślnie 20261115)\n"
         "  --no-control     bez funkcji kontrolnej XOR-fold\n"
         "  --skip-timing    pomiń pomiar czasu haszowania\n";
}

Options parse_args(int argc, char **argv) {
  Options o;
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    auto next = [&]() -> std::string {
      if (i + 1 >= argc)
        throw std::runtime_error("brak wartości dla " + a);
      return argv[++i];
    };
    if (a == "--out")
      o.out = next();
    else if (a == "--msg-len")
      o.msg_len = std::stoul(next());
    else if (a == "--avalanche")
      o.avalanche = std::stoul(next());
    else if (a == "--samples")
      o.samples = std::stoul(next());
    else if (a == "--reps")
      o.reps = std::stoul(next());
    else if (a == "--seed")
      o.seed = std::stoull(next());
    else if (a == "--no-control")
      o.control = false;
    else if (a == "--skip-timing")
      o.skip_timing = true;
    else if (a == "-h" || a == "--help") {
      print_usage();
      std::exit(0);
    } else
      throw std::runtime_error("nieznana opcja: " + a);
  }
  if (o.msg_len < 8 || o.avalanche < 2 || o.samples < 4 || o.reps < 1)
    throw std::runtime_error("niepoprawne parametry (msg-len >= 8, "
                             "avalanche >= 2, samples >= 4, reps >= 1)");
  return o;
}
