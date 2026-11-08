#include "stats.hpp"

#include <algorithm>
#include <cmath>

namespace {

// Percentyl z interpolacją liniową (jak numpy.percentile, method="linear").
double percentile(const std::vector<double> &sorted, double p) {
  if (sorted.empty())
    return 0;
  double pos = p / 100.0 * static_cast<double>(sorted.size() - 1);
  auto lo = static_cast<std::size_t>(pos);
  std::size_t hi = std::min(lo + 1, sorted.size() - 1);
  double frac = pos - static_cast<double>(lo);
  return sorted[lo] + (sorted[hi] - sorted[lo]) * frac;
}

} // namespace

Stats compute_stats(std::vector<double> v) {
  Stats s;
  s.n = v.size();
  if (v.empty())
    return s;
  std::sort(v.begin(), v.end());
  for (double x : v)
    s.total += x;
  s.mean = s.total / static_cast<double>(s.n);
  double acc = 0;
  for (double x : v)
    acc += (x - s.mean) * (x - s.mean);
  s.stddev = s.n > 1 ? std::sqrt(acc / static_cast<double>(s.n - 1)) : 0;
  s.median = percentile(v, 50);
  s.p95 = percentile(v, 95);
  s.min = v.front();
  s.max = v.back();
  return s;
}
