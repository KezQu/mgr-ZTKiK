// Porównanie wydajności RSA, AES i 3DES (OpenSSL 3, EVP API).
// Wynik: plik JSON ze statystykami (średnia, mediana, p95, suma) do dalszej
// analizy w Pythonie (plots.py).

#include "cipher_benchmark.hpp"
#include "keygen_benchmark.hpp"
#include "options.hpp"
#include "results_json.hpp"

#include <fstream>
#include <iostream>
#include <stdexcept>

int main(int argc, char **argv) {
  try {
    Options opt = parse_args(argc, argv);

    std::vector<KeygenResult> keygen;
    if (!opt.skip_keygen)
      keygen = run_keygen_benchmark(opt);

    std::vector<CipherResult> cipher;
    if (!opt.skip_cipher)
      cipher = run_cipher_benchmark(opt);

    std::ofstream f(opt.out);
    if (!f)
      throw std::runtime_error("nie można otworzyć pliku " + opt.out);
    f << results_to_json(opt, keygen, cipher);
    std::cerr << "Zapisano wyniki do " << opt.out << "\n";
  } catch (const std::exception &e) {
    std::cerr << "Błąd: " << e.what() << "\n";
    return 1;
  }
  return 0;
}
