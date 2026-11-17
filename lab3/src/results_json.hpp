// Zapis wyników do pliku JSON (analiza i wykresy: plots.py).
#pragma once

#include "datasets.hpp"
#include "options.hpp"
#include "stat_tests.hpp"

#include <string>
#include <vector>

struct FunctionReport {
  std::string name, implementation;
  bool cryptographic = true;
  std::vector<DatasetHashing> hashing;
  std::vector<HammingResult> hamming;
  std::vector<PredictionResult> prediction;
  std::vector<RunsResult> runs;
  std::vector<TimingResult> timing;
};

std::string results_to_json(const Options &opt,
                            const std::vector<const Dataset *> &datasets,
                            const std::vector<FunctionReport> &functions);
