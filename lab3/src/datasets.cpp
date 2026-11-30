#include "datasets.hpp"

#include <random>

Datasets make_datasets(std::size_t count, std::size_t msg_len,
                       std::uint64_t seed) {
  std::mt19937_64 rng(seed);
  std::uniform_int_distribution<int> byte(0, 255);
  std::uniform_int_distribution<std::size_t> bit(0, msg_len * 8 - 1);

  Datasets d;
  d.random.reserve(count);
  d.flipped.reserve(count);
  for (std::size_t i = 0; i < count; ++i) {
    Bytes m(msg_len);
    for (auto &b : m) {
      b = static_cast<std::uint8_t>(byte(rng));
    }
    Bytes f = m;
    std::size_t pos = bit(rng);
    f[pos / 8] ^= static_cast<std::uint8_t>(0x80u >> (pos % 8));
    d.random.push_back(std::move(m));
    d.flipped.push_back(std::move(f));
  }
  return d;
}
