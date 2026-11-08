// Statystyki opisowe serii pomiarów czasu.
#pragma once

#include <cstddef>
#include <vector>

// Wszystkie czasy w nanosekundach.
struct Stats {
  std::size_t n = 0;
  double mean = 0, median = 0, p95 = 0, min = 0, max = 0, stddev = 0, total = 0;
};

Stats compute_stats(std::vector<double> samples);
