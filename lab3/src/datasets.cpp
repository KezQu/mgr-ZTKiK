#include "datasets.hpp"

#include <random>

Dataset make_random_dataset(std::size_t n, std::size_t len,
                            std::uint64_t seed) {
  Dataset ds("random", "losowe wiadomości", len);
  ds.reserve(n);
  std::mt19937_64 rng(seed);
  for (std::size_t i = 0; i < n; ++i) {
    std::uint8_t *m = ds.append();
    for (std::size_t b = 0; b < len; b += 8) {
      std::uint64_t r = rng();
      for (std::size_t k = 0; k < 8 && b + k < len; ++k)
        m[b + k] = static_cast<std::uint8_t>(r >> (8 * k));
    }
  }
  return ds;
}

Dataset make_counter_dataset(std::size_t n, std::size_t len) {
  Dataset ds("counter", "licznik 0, 1, 2, ...", len);
  ds.reserve(n);
  for (std::size_t i = 0; i < n; ++i) {
    std::uint8_t *m = ds.append();
    std::uint64_t v = i;
    for (std::size_t k = 0; k < 8 && k < len; ++k, v >>= 8)
      m[len - 1 - k] = static_cast<std::uint8_t>(v);
  }
  return ds;
}

Dataset make_low_weight_dataset(std::size_t len) {
  Dataset ds("low_weight", "wiadomości o wadze Hamminga <= 2", len);
  const std::size_t bits = 8 * len;
  ds.reserve(1 + bits + bits * (bits - 1) / 2);
  ds.append();
  for (std::size_t i = 0; i < bits; ++i)
    flip_bit(ds.append(), i);
  for (std::size_t i = 0; i < bits; ++i)
    for (std::size_t j = i + 1; j < bits; ++j) {
      std::uint8_t *m = ds.append();
      flip_bit(m, i);
      flip_bit(m, j);
    }
  return ds;
}
