#pragma once

#include <cstdint>
#include <vector>

#include "hash_function.hpp"

struct Datasets {
  std::vector<Bytes> random;
  std::vector<Bytes> flipped;
};

Datasets make_datasets(std::size_t count, std::size_t msg_len,
                       std::uint64_t seed);
