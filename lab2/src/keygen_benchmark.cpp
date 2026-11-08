#include "keygen_benchmark.hpp"

#include "aes.hpp"
#include "rsa.hpp"
#include "tdes.hpp"
#include "timer.hpp"

#include <functional>
#include <iostream>
#include <optional>

namespace {

struct SeriesTimes {
  std::vector<double> per_key_ns;
  double wall_ns = 0;
};

// Generuje serię n kluczy typu Key, mierząc czas każdego klucza oraz całej
// serii. Klucze są przechowywane do końca serii ("baza kluczy użytkowników").
template <typename Key, typename Generate>
SeriesTimes run_series(std::size_t n, const Generate &generate) {
  std::vector<Key> store;
  store.reserve(n);
  SeriesTimes t;
  t.per_key_ns.reserve(n);

  auto t0 = Clock::now();
  for (std::size_t i = 0; i < n; ++i) {
    std::optional<Key> key;
    t.per_key_ns.push_back(time_ns([&] { key.emplace(generate()); }));
    store.push_back(std::move(*key));
  }
  t.wall_ns = elapsed_ns(t0);
  return t;
}

// Opis jednego algorytmu do pomiaru, niezależny od typu klucza.
struct KeygenCase {
  std::string name;
  std::string family;
  int key_bits;
  std::size_t max_count;
  std::function<SeriesTimes(std::size_t)> run_series;
};

template <typename Key, typename Generate>
KeygenCase make_case(std::string name, std::string family, int key_bits,
                     std::size_t max_count, Generate generate) {
  return {std::move(name), std::move(family), key_bits, max_count,
          [generate](std::size_t n) { return run_series<Key>(n, generate); }};
}

std::vector<KeygenCase> make_cases(const Options &opt) {
  std::vector<KeygenCase> cases;
  for (int bits : {2048, 3072, 4096})
    cases.push_back(make_case<RsaKeyPair>(
        "RSA-" + std::to_string(bits), "RSA", bits, opt.max_keys_rsa(bits),
        [bits] { return RsaKeyPair::generate(bits); }));
  for (int bits : {128, 256})
    cases.push_back(make_case<AesKey>(
        "AES-" + std::to_string(bits), "AES", bits, opt.max_keys_sym,
        [bits] { return AesKey::generate(bits); }));
  cases.push_back(make_case<TripleDesKey>(
      "3DES-168", "3DES", TripleDesKey::kBits, opt.max_keys_sym,
      [] { return TripleDesKey::generate(); }));
  return cases;
}

// 1, 10, 100, ... <= max
std::vector<std::size_t> counts_up_to(std::size_t max) {
  std::vector<std::size_t> c;
  for (std::size_t n = 1; n <= max; n *= 10)
    c.push_back(n);
  return c;
}

} // namespace

std::vector<KeygenResult> run_keygen_benchmark(const Options &opt) {
  std::vector<KeygenResult> results;
  for (const KeygenCase &c : make_cases(opt)) {
    c.run_series(1); // rozgrzewka (inicjalizacja providera / DRBG)
    for (std::size_t n : counts_up_to(c.max_count)) {
      SeriesTimes t = c.run_series(n);
      KeygenResult r{c.name, c.family,  c.key_bits,
                     n,      t.wall_ns, compute_stats(t.per_key_ns)};
      std::cerr << "[keygen] " << r.algorithm << " n=" << n
                << " mean=" << r.per_key.mean / 1e3
                << " us median=" << r.per_key.median / 1e3
                << " us p95=" << r.per_key.p95 / 1e3
                << " us series=" << r.series_wall_ns / 1e6 << " ms\n";
      results.push_back(std::move(r));
    }
  }
  return results;
}
