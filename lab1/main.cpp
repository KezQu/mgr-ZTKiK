#include <algorithm>
#include <cstdio>
#include <exception>
#include <iostream>
#include <string>
#include <vector>

#include "affine.hpp"

using namespace affine;

namespace {

void usage(const char *program) {
  std::cerr
      << "Uzycie:\n"
      << "  " << program
      << " decode \"SZYFROGRAM\"                # deszyfrowanie szyfrogramu\n"
      << "  " << program
      << " decode --tries N \"SZYFROGRAM\"      # + N kolejnych kluczy po "
         "znalezieniu\n"
      << "  " << program
      << " decode --tries all \"SZYFROGRAM\"    # wszystkie hipotezy\n";
}

std::string join_args(int argc, char *argv[], int from) {
  std::string s;
  for (int i = from; i < argc; ++i) {
    if (i > from)
      s += ' ';
    s += argv[i];
  }
  return s;
}

void print_ineffective(const std::vector<Ineffective> &ineffective) {
  std::cout << "\nKlucze nieskuteczne: ";
  if (ineffective.empty())
    std::cout << "brak";
  for (size_t i = 0; i < ineffective.size(); ++i) {
    const auto &n = ineffective[i];
    std::cout << (i ? ", " : "") << '(' << n.a << ", " << n.b << ") "
              << n.reason;
  }
  std::cout << "\n";
}

bool parse_tries(const std::string &value, int &tries) {
  if (value == "all") {
    tries = kAllTries;
    return true;
  }
  try {
    size_t pos;
    tries = std::stoi(value, &pos);
    if (pos == value.size() && tries >= 0)
      return true;
  } catch (const std::exception &) {
  }
  std::cerr << "--tries wymaga liczby >= 0 albo \"all\".\n";
  return false;
}

void print_ranking(const Result &res) {
  std::vector<Candidate> ranking = res.candidates;
  std::stable_sort(
      ranking.begin(), ranking.end(),
      [](const Candidate &x, const Candidate &y) { return x.score > y.score; });
  std::cout << "\nRanking sprawdzonych kluczy (wg M):\n";
  for (size_t i = 0; i < ranking.size(); ++i) {
    const auto &c = ranking[i];
    bool chosen = res.key && res.key->first == c.a && res.key->second == c.b;
    std::printf("%3zu. (a, b) = (%2d, %2d)  M = %.3f  %s...%s\n", i + 1, c.a,
                c.b, c.score, c.plaintext.substr(0, 30).c_str(),
                chosen ? "  <- wybrany" : "");
  }
}

void print_found_key(const Result &res, const std::string &ciphertext) {
  auto [a, b] = *res.key;
  std::cout << "\nZNALEZIONY KLUCZ: (a, b) = (" << a << ", " << b << ")\n"
            << "Deszyfrowanie: d(y) = " << inverse(a) << "*(y - " << b
            << ") mod 26\n"
            << "Tekst jawny: " << res.plaintext << "\n"
            << "Sprawdzenie: encrypt(plaintext) == ciphertext -> "
            << (encrypt(res.plaintext, a, b) == ciphertext ? "True" : "False")
            << "\n";
}

int run_decode(int argc, char *argv[]) {
  int first = 2;
  int extra_tries = 0;
  if (argc > first && std::string(argv[first]) == "--tries") {
    if (argc <= first + 1) {
      usage(argv[0]);
      return 1;
    }
    if (!parse_tries(argv[first + 1], extra_tries))
      return 1;
    first += 2;
  }
  if (argc <= first) {
    usage(argv[0]);
    return 1;
  }
  std::string ciphertext = clean(join_args(argc, argv, first));
  if (ciphertext.empty()) {
    std::cerr << "Szyfrogram nie zawiera liter A-Z.\n";
    return 1;
  }
  std::cout << "Szyfrogram (" << ciphertext.size() << " liter): " << ciphertext
            << "\n\n";
  Result res = cryptanalysis(ciphertext, 0.055, extra_tries);
  print_ineffective(res.ineffective);
  if (extra_tries != 0)
    print_ranking(res);

  if (!res.key) {
    std::cout << "Nie znaleziono klucza - szyfrogram moze byc za krotki.\n";
    return 2;
  }
  print_found_key(res, ciphertext);
  return 0;
}

} // namespace

int main(int argc, char *argv[]) {
  std::string mode = argc > 1 ? argv[1] : "";
  if (mode == "decode")
    return run_decode(argc, argv);
  usage(argv[0]);
  return 1;
}
