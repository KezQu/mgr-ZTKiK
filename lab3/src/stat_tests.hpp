#pragma once

#include <vector>

#include "hash_function.hpp"

constexpr double Z_CRIT = 1.959963984540054;

int bit_at(const Bytes &b, std::size_t i);
int hamming_distance(const Bytes &a, const Bytes &b);

struct HammingResult {
  double mean = 0, sd = 0, expected = 0, z = 0;
  bool pass = false;
  std::vector<long> histogram;
};
HammingResult hamming_test(const std::vector<Bytes> &a,
                           const std::vector<Bytes> &b);

struct BitPredictionResult {
  std::vector<double> po1;
  std::vector<double> z;
  int failed_positions = 0;
  double max_abs_z = 0;
};
BitPredictionResult bit_prediction_test(const std::vector<Bytes> &digests);

struct RunsResult {
  double mean_runs = 0, mean_z = 0, sd_z = 0;
  long rejected = 0;
  double rejected_fraction = 0;
  double hist_min = -5, hist_step = 0.25;
  std::vector<long> z_histogram;
};
double runs_z(const Bytes &digest, int *runs_out = nullptr);
RunsResult runs_test(const std::vector<Bytes> &digests);
