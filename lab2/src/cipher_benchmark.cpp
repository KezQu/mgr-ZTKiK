#include "cipher_benchmark.hpp"

#include "aes.hpp"
#include "rsa.hpp"
#include "tdes.hpp"
#include "timer.hpp"

#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <utility>

namespace {

constexpr std::size_t KB = 1024;
constexpr std::size_t MB = 1024 * KB;

// Rozmiary danych dla AES i 3DES (z treści laboratorium).
const std::vector<std::size_t> kSymmetricSizes = {
    128, 512, 2 * KB, 8 * KB, 32 * KB, 1 * MB, 4 * MB, 16 * MB};

// RSA-OAEP szyfruje tylko krótkie wiadomości (1-300 B), ograniczone dodatkowo
// przez max_plaintext_size() danego klucza.
const std::vector<std::size_t> kRsaSizes = {1, 32, 64, 128, 190, 256, 300};

// Rozgrzewka czasowa przed pomiarami każdego szyfru: kilka pojedynczych
// wywołań to za mało, by procesor podniósł taktowanie po okresie bezczynności.
constexpr std::chrono::milliseconds kCpuWarmup{100};

struct CipherCase {
  std::unique_ptr<Cipher> cipher;
  std::vector<std::size_t> sizes;
};

std::vector<std::size_t> sizes_up_to(const std::vector<std::size_t> &sizes,
                                     std::size_t max) {
  std::vector<std::size_t> v;
  for (std::size_t s : sizes)
    if (s <= max)
      v.push_back(s);
  return v;
}

std::vector<CipherCase> make_cases() {
  std::vector<CipherCase> cases;
  for (int bits : {128, 256})
    cases.push_back(
        {std::make_unique<AesGcm>(AesKey::generate(bits)), kSymmetricSizes});
  cases.push_back({std::make_unique<TripleDesCbc>(TripleDesKey::generate()),
                   kSymmetricSizes});
  for (int bits : {2048, 3072, 4096}) {
    auto rsa = std::make_unique<RsaOaep>(RsaKeyPair::generate(bits));
    auto sizes = sizes_up_to(kRsaSizes, rsa->max_plaintext_size());
    cases.push_back({std::move(rsa), std::move(sizes)});
  }
  return cases;
}

// Jeden pomiar: szyfrowanie i deszyfrowanie świeżych losowych danych.
// Dane, IV i bufory są przygotowywane poza mierzonym fragmentem (w RAM).
// Zwraca czasy (szyfrowanie, deszyfrowanie) w ns.
std::pair<double, double> measure_once(Cipher &cipher, std::size_t size) {
  Bytes plaintext = random_bytes(size);
  Bytes iv = random_bytes(cipher.iv_size());
  Buffer ciphertext(cipher.buffer_size(size));
  Buffer decrypted(cipher.buffer_size(size));

  double t_enc = time_ns([&] { cipher.encrypt(iv, plaintext, ciphertext); });
  double t_dec = time_ns([&] { cipher.decrypt(iv, ciphertext, decrypted); });

  if (decrypted.size != size ||
      std::memcmp(decrypted.data.data(), plaintext.data(), size) != 0)
    throw std::runtime_error(cipher.name() + ": niezgodność po deszyfrowaniu");
  return {t_enc, t_dec};
}

CipherResult measure_size(Cipher &cipher, std::size_t size,
                          const Options &opt) {
  CipherResult r;
  r.algorithm = cipher.name();
  r.family = cipher.family();
  r.mode = cipher.mode();
  r.key_bits = cipher.key_bits();
  r.size_bytes = size;
  r.warmup = opt.warmup;

  for (std::size_t i = 0; i < opt.warmup + opt.reps; ++i) {
    auto [t_enc, t_dec] = measure_once(cipher, size);
    if (i < opt.warmup)
      continue;
    r.encrypt_samples_ns.push_back(t_enc);
    r.decrypt_samples_ns.push_back(t_dec);
  }
  r.encrypt = compute_stats(r.encrypt_samples_ns);
  r.decrypt = compute_stats(r.decrypt_samples_ns);
  return r;
}

} // namespace

std::vector<CipherResult> run_cipher_benchmark(const Options &opt) {
  std::vector<CipherResult> results;
  for (CipherCase &c : make_cases()) {
    auto t0 = Clock::now();
    while (Clock::now() - t0 < kCpuWarmup)
      measure_once(*c.cipher, c.sizes.front());

    for (std::size_t size : c.sizes) {
      CipherResult r = measure_size(*c.cipher, size, opt);
      std::cerr << "[cipher] " << r.algorithm << " size=" << size
                << " enc_med=" << r.encrypt.median / 1e3
                << " us dec_med=" << r.decrypt.median / 1e3 << " us\n";
      results.push_back(std::move(r));
    }
  }
  return results;
}
