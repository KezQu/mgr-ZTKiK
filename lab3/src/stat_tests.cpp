#include "stat_tests.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

int bit_at(const Bytes &b, std::size_t i) {
  return (b[i / 8] >> (7 - i % 8)) & 1;
}

int hamming_distance(const Bytes &a, const Bytes &b) {
  if (a.size() != b.size())
    throw std::invalid_argument("hamming_distance: różne długości");
  int d = 0;
  for (std::size_t i = 0; i < a.size(); ++i)
    d += __builtin_popcount(a[i] ^ b[i]);
  return d;
}

HammingResult hamming_test(const std::vector<Bytes> &a,
                           const std::vector<Bytes> &b) {
  const std::size_t n_bits = a.front().size() * 8;
  const double N = static_cast<double>(a.size());
  HammingResult r;
  r.histogram.assign(n_bits + 1, 0);
  double sum = 0, sum_sq = 0;
  for (std::size_t i = 0; i < a.size(); ++i) {
    int d = hamming_distance(a[i], b[i]);
    r.histogram[d]++;
    sum += d;
    sum_sq += static_cast<double>(d) * d;
  }
  r.mean = sum / N;
  r.sd = std::sqrt((sum_sq - N * r.mean * r.mean) / (N - 1));
  r.expected = n_bits / 2.0;
  r.z = (r.mean - r.expected) / r.sd * std::sqrt(N);
  r.pass = std::abs(r.z) <= Z_CRIT;
  return r;
}

BitPredictionResult bit_prediction_test(const std::vector<Bytes> &digests) {
  const std::size_t n_bits = digests.front().size() * 8;
  const double P = static_cast<double>(digests.size());
  std::vector<long> ones(n_bits, 0);
  for (const auto &d : digests)
    for (std::size_t i = 0; i < n_bits; ++i)
      ones[i] += bit_at(d, i);

  BitPredictionResult r;
  for (std::size_t i = 0; i < n_bits; ++i) {
    double p = ones[i] / P;
    double sd = std::sqrt(p * (1 - p));
    double z = sd > 0 ? (p - 0.5) / sd * std::sqrt(P) : INFINITY;
    r.po1.push_back(p);
    r.z.push_back(z);
    r.max_abs_z = std::max(r.max_abs_z, std::abs(z));
    if (std::abs(z) > Z_CRIT)
      r.failed_positions++;
  }
  return r;
}

double runs_z(const Bytes &digest, int *runs_out) {
  const std::size_t n = digest.size() * 8;
  double n1 = 0;
  int runs = 1;
  for (std::size_t i = 0; i < n; ++i) {
    n1 += bit_at(digest, i);
    if (i > 0 && bit_at(digest, i) != bit_at(digest, i - 1))
      runs++;
  }
  double n0 = n - n1;
  if (runs_out)
    *runs_out = runs;
  double expected = 2 * n0 * n1 / (n0 + n1) + 1;
  double var = 2 * n0 * n1 * (2 * n0 * n1 - n0 - n1) /
               ((n0 + n1) * (n0 + n1) * (n0 + n1 - 1));
  return var > 0 ? (runs - expected) / std::sqrt(var) : 0.0;
}

RunsResult runs_test(const std::vector<Bytes> &digests) {
  RunsResult r;
  const int bins = static_cast<int>(-2 * r.hist_min / r.hist_step);
  r.z_histogram.assign(bins, 0);
  double sum_r = 0, sum_z = 0, sum_z2 = 0;
  for (const auto &d : digests) {
    int runs = 0;
    double z = runs_z(d, &runs);
    sum_r += runs;
    sum_z += z;
    sum_z2 += z * z;
    if (std::abs(z) > Z_CRIT)
      r.rejected++;
    int bin = static_cast<int>(std::floor((z - r.hist_min) / r.hist_step));
    r.z_histogram[std::clamp(bin, 0, bins - 1)]++;
  }
  const double N = static_cast<double>(digests.size());
  r.mean_runs = sum_r / N;
  r.mean_z = sum_z / N;
  r.sd_z = std::sqrt((sum_z2 - N * r.mean_z * r.mean_z) / (N - 1));
  r.rejected_fraction = r.rejected / N;
  return r;
}
