// Testy statystyczne funkcji skrótu i pomiar czasu haszowania.
#pragma once

#include "datasets.hpp"
#include "hash_function.hpp"
#include "stat_math.hpp"

#include <cstdint>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// 1. Test odległości Hamminga (efekt lawinowy). Dla każdej wiadomości bazowej
// m i każdego bitu i wejścia liczone jest HD(H(m), H(m xor e_i)). Dla
// idealnej funkcji HD ~ B(256, 1/2), a każdy bit wyjścia zmienia się
// z prawdopodobieństwem 1/2 niezależnie od bitu wejścia (SAC).
struct HammingResult {
  std::string dataset;
  std::size_t base_messages = 0;
  std::size_t input_bits = 0;
  std::size_t pairs = 0;
  double mean = 0, stddev = 0;
  unsigned min = 0, max = 0;
  std::vector<std::uint64_t> histogram; // HD = 0..256
  Chi2Result binomial_fit;              // zgodność histogramu z B(256, 1/2)

  // Strict Avalanche Criterion: macierz P(bit j wyjścia zmieniony | bit i
  // wejścia zmieniony) o wymiarach input_bits x 256.
  double sac_max_dev = 0;   // max |p_ij - 1/2|
  double sac_mean_abs_dev = 0;
  Chi2Result sac_chi2;      // suma z_ij^2 ~ chi2(input_bits * 256)
  std::size_t sac_cells_over_3_29 = 0; // |z| > 3.29, oczekiwane 0,1 %
  std::vector<double> sac_z_hist_edges;
  std::vector<std::uint64_t> sac_z_hist;
  std::vector<double> sac_flip_by_output_bit; // średnia po bitach wejścia
};

HammingResult hamming_test(HashFunction &h, const Dataset &base,
                           std::size_t n_base);

// ---------------------------------------------------------------------------
// 2. Test predykcji bitów. Wyznacza rozkład jedynek na pozycjach skrótu,
// a następnie próbuje przewidzieć każdy bit skrótu prostymi predyktorami
// uczonymi na pierwszej połowie zbioru i ocenianymi na drugiej.
struct PredictorResult {
  std::string name;
  std::vector<double> accuracy; // dla każdej z 256 pozycji (zbiór testowy)
  double mean_accuracy = 0;
  double max_accuracy = 0;
  std::size_t best_position = 0;
  double p_mean = 1; // H0: średnia trafność = 1/2
  double p_max = 1;  // H0 dla najlepszej pozycji, z poprawką Bonferroniego
};

struct PredictionResult {
  std::string dataset;
  std::size_t samples = 0, train = 0, test = 0;
  std::vector<double> ones_fraction; // P(bit j = 1)
  Chi2Result ones_chi2;              // suma z_j^2 ~ chi2(256)
  double ones_max_abs_z = 0;
  std::vector<PredictorResult> predictors;
};

PredictionResult prediction_test(const Dataset &ds,
                                 const std::vector<Digest> &digests);

// ---------------------------------------------------------------------------
// 3. Test serii (NIST SP 800-22, p. 2.3) dla ciągu bitów powstałego
// z konkatenacji skrótów oraz dla każdego skrótu osobno; dodatkowo rozkład
// długości serii.
struct RunsResult {
  std::string dataset;
  // Cały ciąg bitów.
  std::uint64_t n_bits = 0, ones = 0, runs = 0;
  double pi = 0, expected_runs = 0, z = 0, p = 0;
  bool prerequisite_ok = false;
  std::uint64_t longest_run = 0;
  double expected_longest_run = 0;
  // Rozkład długości serii (ostatni przedział: długość >= max).
  std::vector<std::uint64_t> run_len_ones, run_len_zeros;
  std::vector<double> run_len_expected_ones, run_len_expected_zeros;
  Chi2Result run_len_fit;
  // Test serii dla każdego 256-bitowego skrótu osobno.
  std::size_t digests = 0, digest_pass = 0, digest_prereq_fail = 0;
  // Odsetek zaliczonych (alfa = 0,01) oraz jego wartość oczekiwana dla
  // losowych 256-bitowych ciągów z przedziałem +-3 sigma.
  double digest_pass_rate = 0, pass_rate_expected = 0;
  double pass_rate_low = 0, pass_rate_high = 0;
  std::vector<std::uint64_t> digest_runs_hist; // liczba serii 0..256
  Chi2Result digest_runs_fit; // zgodność z 1 + B(255, 1/2)
};

RunsResult runs_test(const std::string &dataset,
                     const std::vector<Digest> &digests);

// ---------------------------------------------------------------------------
// 4. Czas haszowania.
struct TimingResult {
  std::size_t size_bytes = 0, iterations = 0;
  Summary per_hash_ns;
  double throughput_mib_s = 0;
};

std::vector<TimingResult> timing_test(HashFunction &h,
                                      const std::vector<std::size_t> &sizes,
                                      std::size_t reps, std::uint64_t seed);

struct DatasetHashing {
  std::string dataset;
  std::size_t messages = 0, msg_len = 0;
  double total_ns = 0, mean_ns = 0;
};

// Haszuje wszystkie wiadomości zbioru, mierząc łączny czas.
std::vector<Digest> hash_dataset(HashFunction &h, const Dataset &ds,
                                 DatasetHashing &timing);
