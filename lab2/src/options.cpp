#include "options.hpp"

#include <cstdlib>
#include <iostream>
#include <stdexcept>

std::size_t Options::max_keys_rsa(int bits) const {
  switch (bits) {
  case 2048:
    return max_keys_rsa2048;
  case 3072:
    return max_keys_rsa3072;
  default:
    return max_keys_rsa4096;
  }
}

void print_usage() {
  std::cout
      << "Użycie: ./bench [opcje]\n"
         "  --out PLIK            plik wynikowy JSON (domyślnie results.json)\n"
         "  --reps N              liczba pomiarów na rozmiar (domyślnie 30)\n"
         "  --warmup N            liczba pomiarów rozgrzewkowych (domyślnie "
         "2)\n"
         "  --max-keys-sym N      maks. liczba kluczy AES/3DES (domyślnie "
         "1000000)\n"
         "  --max-keys-rsa2048 N  maks. liczba kluczy RSA-2048 (domyślnie "
         "1000)\n"
         "  --max-keys-rsa3072 N  maks. liczba kluczy RSA-3072 (domyślnie "
         "1000)\n"
         "  --max-keys-rsa4096 N  maks. liczba kluczy RSA-4096 (domyślnie "
         "1000)\n"
         "  --skip-keygen         pomiń część 1 (generowanie kluczy)\n"
         "  --skip-cipher         pomiń część 2 (szyfrowanie/deszyfrowanie)\n";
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
    else if (a == "--reps")
      o.reps = std::stoul(next());
    else if (a == "--warmup")
      o.warmup = std::stoul(next());
    else if (a == "--max-keys-sym")
      o.max_keys_sym = std::stoul(next());
    else if (a == "--max-keys-rsa2048")
      o.max_keys_rsa2048 = std::stoul(next());
    else if (a == "--max-keys-rsa3072")
      o.max_keys_rsa3072 = std::stoul(next());
    else if (a == "--max-keys-rsa4096")
      o.max_keys_rsa4096 = std::stoul(next());
    else if (a == "--skip-keygen")
      o.skip_keygen = true;
    else if (a == "--skip-cipher")
      o.skip_cipher = true;
    else if (a == "-h" || a == "--help") {
      print_usage();
      std::exit(0);
    } else
      throw std::runtime_error("nieznana opcja: " + a);
  }
  return o;
}
