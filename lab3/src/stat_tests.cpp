#include "stat_tests.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <random>
#include <string>
#include <unordered_map>

namespace {

using Clock = std::chrono::steady_clock;

double elapsed_ns(Clock::time_point since) {
  return std::chrono::duration<double, std::nano>(Clock::now() - since)
      .count();
}

struct Words {
  std::uint64_t w[DIGEST_BYTES / 8];
};

// Skrót jako 4 słowa 64-bitowe (kolejność bitów nie ma znaczenia dla HD).
Words to_words(const Digest &d) {
  Words r;
  for (std::size_t k = 0; k < 4; ++k) {
    r.w[k] = 0;
    for (std::size_t b = 0; b < 8; ++b)
      r.w[k] = (r.w[k] << 8) | d[8 * k + b];
  }
  return r;
}

// Macierz bitów zapisana kolumnami: kolumna = jedna cecha (bit wejścia lub
// wyjścia), kolejne bity kolumny = kolejne próbki. Pozwala liczyć zgodność
// dwóch cech dla tysięcy próbek jednocześnie za pomocą XOR i popcount.
class BitColumns {
public:
  BitColumns(std::size_t features, std::size_t samples)
      : words_((samples + 63) / 64), samples_(samples),
        data_(features * words_, 0) {}

  void set(std::size_t feature, std::size_t sample) {
    data_[feature * words_ + sample / 64] |= std::uint64_t{1} << (sample % 64);
  }
  const std::uint64_t *col(std::size_t f) const {
    return data_.data() + f * words_;
  }
  std::size_t samples() const { return samples_; }

  // Liczba próbek, w których cechy się różnią (bity dopełnienia są zerami).
  std::uint64_t diff(const std::uint64_t *a, const std::uint64_t *b) const {
    std::uint64_t d = 0;
    for (std::size_t i = 0; i < words_; ++i)
      d += __builtin_popcountll(a[i] ^ b[i]);
    return d;
  }
  std::uint64_t ones(const std::uint64_t *a) const {
    std::uint64_t d = 0;
    for (std::size_t i = 0; i < words_; ++i)
      d += __builtin_popcountll(a[i]);
    return d;
  }

private:
  std::size_t words_, samples_;
  std::vector<std::uint64_t> data_;
};

void fill_columns(BitColumns &in, BitColumns &out, const Dataset &ds,
                  const std::vector<Digest> &digests, std::size_t from) {
  for (std::size_t s = 0; s < out.samples(); ++s) {
    const std::uint8_t *m = ds.msg(from + s);
    for (std::size_t i = 0; i < ds.msg_bits(); ++i)
      if (get_bit(m, i))
        in.set(i, s);
    for (std::size_t j = 0; j < DIGEST_BITS; ++j)
      if (get_bit(digests[from + s].data(), j))
        out.set(j, s);
  }
}

void summarize_predictor(PredictorResult &r,
                         const std::vector<std::uint64_t> &correct,
                         std::size_t n) {
  r.accuracy.resize(correct.size());
  std::uint64_t total = 0;
  for (std::size_t j = 0; j < correct.size(); ++j) {
    r.accuracy[j] = static_cast<double>(correct[j]) / n;
    total += correct[j];
  }
  auto best = std::max_element(correct.begin(), correct.end());
  r.best_position = static_cast<std::size_t>(best - correct.begin());
  r.max_accuracy = r.accuracy[r.best_position];
  const double m = static_cast<double>(correct.size()) * n;
  r.mean_accuracy = total / m;
  r.p_mean = normal_two_sided_p((total - m / 2) / std::sqrt(m / 4));
  const double z_max = (*best - n / 2.0) / std::sqrt(n / 4.0);
  r.p_max = std::min(1.0, correct.size() * normal_upper_p(z_max));
}

// Najlepszy predyktor postaci "bit_j = cecha" lub "bit_j = NOT cecha"
// wybrany na zbiorze uczącym i oceniony na testowym. Gdy previous_only,
// bit j jest przewidywany wyłącznie z bitów k < j tego samego skrótu (test
// następnego bitu); każda para (j, k) występuje wtedy tylko raz, więc wyniki
// dla różnych pozycji są nieskorelowane. Bit 0 nie ma poprzedników - dla
// niego używany jest predyktor stały (częstszy bit w zbiorze uczącym).
std::vector<std::uint64_t>
best_feature_predictor(const BitColumns &feat_tr, const BitColumns &out_tr,
                       const BitColumns &feat_te, const BitColumns &out_te,
                       std::size_t n_features, bool previous_only) {
  std::vector<std::uint64_t> correct(DIGEST_BITS);
  for (std::size_t j = 0; j < DIGEST_BITS; ++j) {
    const std::size_t limit = previous_only ? j : n_features;
    if (limit == 0) {
      const bool one = 2 * out_tr.ones(out_tr.col(j)) >= out_tr.samples();
      const std::uint64_t o = out_te.ones(out_te.col(j));
      correct[j] = one ? o : out_te.samples() - o;
      continue;
    }
    std::uint64_t best_score = 0;
    std::size_t best_f = 0;
    bool best_negated = false;
    for (std::size_t f = 0; f < limit; ++f) {
      std::uint64_t d = out_tr.diff(feat_tr.col(f), out_tr.col(j));
      std::uint64_t agree = out_tr.samples() - d;
      if (std::max(agree, d) > best_score) {
        best_score = std::max(agree, d);
        best_f = f;
        best_negated = d > agree;
      }
    }
    std::uint64_t d = out_te.diff(feat_te.col(best_f), out_te.col(j));
    correct[j] = best_negated ? d : out_te.samples() - d;
  }
  return correct;
}

} // namespace

// ---------------------------------------------------------------------------

HammingResult hamming_test(HashFunction &h, const Dataset &base,
                           std::size_t n_base) {
  HammingResult r;
  r.dataset = base.id();
  r.base_messages = std::min(n_base, base.size());
  r.input_bits = base.msg_bits();
  r.histogram.assign(DIGEST_BITS + 1, 0);
  std::vector<std::uint32_t> flips(r.input_bits * DIGEST_BITS, 0);
  std::vector<std::uint32_t> trials(r.input_bits, 0);

  // Para {m, m xor e_i} może się powtórzyć, gdy m xor e_i też jest
  // wiadomością bazową (np. kolejne wartości licznika). Liczymy ją raz,
  // aby próby pozostały niezależne.
  std::unordered_map<std::string, std::size_t> base_index;
  auto key = [&](const std::uint8_t *m) {
    return std::string(reinterpret_cast<const char *>(m), base.msg_len());
  };
  for (std::size_t b = 0; b < r.base_messages; ++b)
    base_index.emplace(key(base.msg(b)), b);

  Bytes msg(base.msg_len());
  Digest d1;
  double sum = 0, sum_sq = 0;
  r.min = DIGEST_BITS;
  for (std::size_t b = 0; b < r.base_messages; ++b) {
    std::copy(base.msg(b), base.msg(b) + base.msg_len(), msg.begin());
    const Words w0 = to_words(h.hash(msg));
    for (std::size_t i = 0; i < r.input_bits; ++i) {
      flip_bit(msg.data(), i);
      auto other = base_index.find(key(msg.data()));
      const bool duplicate = other != base_index.end() && other->second < b;
      if (!duplicate)
        h.hash(msg.data(), msg.size(), d1.data());
      flip_bit(msg.data(), i);
      if (duplicate)
        continue;
      trials[i]++;
      r.pairs++;

      const Words w1 = to_words(d1);
      unsigned hd = 0;
      std::uint32_t *row = flips.data() + i * DIGEST_BITS;
      for (std::size_t k = 0; k < 4; ++k) {
        std::uint64_t x = w0.w[k] ^ w1.w[k];
        hd += __builtin_popcountll(x);
        while (x) {
          // Pozycja liczona od najstarszego bitu, zgodnie z get_bit().
          row[64 * k + 63 - __builtin_ctzll(x)]++;
          x &= x - 1;
        }
      }
      r.histogram[hd]++;
      sum += hd;
      sum_sq += static_cast<double>(hd) * hd;
      r.min = std::min(r.min, hd);
      r.max = std::max(r.max, hd);
    }
  }

  r.mean = sum / r.pairs;
  r.stddev = std::sqrt((sum_sq - sum * sum / r.pairs) / (r.pairs - 1));

  std::vector<double> expected = binomial_half_pmf(DIGEST_BITS);
  for (double &e : expected)
    e *= r.pairs;
  r.binomial_fit = chi2_gof(r.histogram, expected);

  // SAC: komórka (i, j) to liczba zmian bitu j w trials[i] próbach.
  const double z_lo = -6, z_step = 0.25;
  const std::size_t z_bins = 48;
  for (std::size_t k = 0; k <= z_bins; ++k)
    r.sac_z_hist_edges.push_back(z_lo + k * z_step);
  r.sac_z_hist.assign(z_bins + 2, 0); // + niedomiar i nadmiar
  r.sac_flip_by_output_bit.assign(DIGEST_BITS, 0);
  double chi2 = 0, abs_dev = 0;
  for (std::size_t i = 0; i < r.input_bits; ++i)
    for (std::size_t j = 0; j < DIGEST_BITS; ++j) {
      const double n = trials[i];
      const double c = flips[i * DIGEST_BITS + j];
      const double z = (c - n / 2) / std::sqrt(n / 4);
      const double dev = std::fabs(c / n - 0.5);
      chi2 += z * z;
      abs_dev += dev;
      r.sac_max_dev = std::max(r.sac_max_dev, dev);
      if (std::fabs(z) > 3.29)
        r.sac_cells_over_3_29++;
      r.sac_flip_by_output_bit[j] += c / n / r.input_bits;
      if (z < z_lo)
        r.sac_z_hist[0]++;
      else if (z >= z_lo + z_bins * z_step)
        r.sac_z_hist[z_bins + 1]++;
      else
        r.sac_z_hist[1 + static_cast<std::size_t>((z - z_lo) / z_step)]++;
    }
  const double cells = static_cast<double>(r.input_bits * DIGEST_BITS);
  r.sac_mean_abs_dev = abs_dev / cells;
  r.sac_chi2 = {chi2, cells, chi2_sf(chi2, cells)};
  return r;
}

// ---------------------------------------------------------------------------

PredictionResult prediction_test(const Dataset &ds,
                                 const std::vector<Digest> &digests) {
  PredictionResult r;
  r.dataset = ds.id();
  r.samples = digests.size();
  r.train = r.samples / 2;
  r.test = r.samples - r.train;

  // Rozkład jedynek na pozycjach (cały zbiór).
  std::vector<std::uint64_t> ones(DIGEST_BITS, 0);
  for (const Digest &d : digests)
    for (std::size_t j = 0; j < DIGEST_BITS; ++j)
      ones[j] += get_bit(d.data(), j);
  const double n = static_cast<double>(r.samples);
  double chi2 = 0;
  for (std::size_t j = 0; j < DIGEST_BITS; ++j) {
    r.ones_fraction.push_back(ones[j] / n);
    const double z = (ones[j] - n / 2) / std::sqrt(n / 4);
    chi2 += z * z;
    r.ones_max_abs_z = std::max(r.ones_max_abs_z, std::fabs(z));
  }
  r.ones_chi2 = {chi2, double(DIGEST_BITS), chi2_sf(chi2, DIGEST_BITS)};

  BitColumns in_tr(ds.msg_bits(), r.train), out_tr(DIGEST_BITS, r.train);
  BitColumns in_te(ds.msg_bits(), r.test), out_te(DIGEST_BITS, r.test);
  fill_columns(in_tr, out_tr, ds, digests, 0);
  fill_columns(in_te, out_te, ds, digests, r.train);

  // P1: stała wartość - bit, który częściej występował w zbiorze uczącym.
  {
    std::vector<std::uint64_t> correct(DIGEST_BITS);
    for (std::size_t j = 0; j < DIGEST_BITS; ++j) {
      const bool predict_one = 2 * out_tr.ones(out_tr.col(j)) >= r.train;
      const std::uint64_t o = out_te.ones(out_te.col(j));
      correct[j] = predict_one ? o : r.test - o;
    }
    PredictorResult p;
    p.name = "majority";
    summarize_predictor(p, correct, r.test);
    r.predictors.push_back(std::move(p));
  }
  // P2: najlepszy pojedynczy bit wiadomości (lub jego negacja).
  {
    PredictorResult p;
    p.name = "input_bit";
    summarize_predictor(p,
                        best_feature_predictor(in_tr, out_tr, in_te, out_te,
                                               ds.msg_bits(), false),
                        r.test);
    r.predictors.push_back(std::move(p));
  }
  // P3: test następnego bitu - najlepszy wcześniejszy bit tego samego skrótu.
  {
    PredictorResult p;
    p.name = "next_bit";
    summarize_predictor(p,
                        best_feature_predictor(out_tr, out_tr, out_te, out_te,
                                               DIGEST_BITS, true),
                        r.test);
    r.predictors.push_back(std::move(p));
  }
  // P4: bit na tej samej pozycji w skrócie poprzedniej wiadomości zbioru.
  {
    std::vector<std::uint64_t> correct(DIGEST_BITS, 0);
    for (std::size_t s = r.train; s < r.samples; ++s)
      for (std::size_t j = 0; j < DIGEST_BITS; ++j)
        correct[j] += get_bit(digests[s].data(), j) ==
                      get_bit(digests[s - 1].data(), j);
    PredictorResult p;
    p.name = "previous_digest";
    summarize_predictor(p, correct, r.test);
    r.predictors.push_back(std::move(p));
  }
  return r;
}

// ---------------------------------------------------------------------------

namespace {

constexpr std::size_t MAX_RUN_LEN = 20;

// p-wartość testu serii NIST SP 800-22 (2.3.4); 0 gdy nie spełniono
// warunku wstępnego |pi - 1/2| < 2 / sqrt(n).
double nist_runs_p(std::uint64_t n, std::uint64_t ones, std::uint64_t runs,
                   bool &prereq_ok, double *z_out = nullptr) {
  const double pi = static_cast<double>(ones) / n;
  prereq_ok = std::fabs(pi - 0.5) < 2.0 / std::sqrt(static_cast<double>(n));
  const double mu = 2.0 * n * pi * (1 - pi);
  const double sigma = 2.0 * std::sqrt(static_cast<double>(n)) * pi * (1 - pi);
  if (z_out)
    *z_out = sigma > 0 ? (runs - mu) / sigma : 0;
  if (!prereq_ok)
    return 0.0;
  return std::erfc(std::fabs(runs - mu) / (std::sqrt(2.0) * sigma));
}

// Dokładne prawdopodobieństwo zaliczenia testu serii (alfa = 0,01) przez
// losowy ciąg n bitów. Dla ustalonej liczby jedynek k liczba serii ma znany
// rozkład kombinatoryczny; przy n = 256 statystyka jest dyskretna, więc
// wynik nieco różni się od nominalnego 1 - alfa.
double exact_runs_pass_probability(std::uint64_t n) {
  auto ln_c = [](double a, double b) -> double {
    if (b < 0 || b > a)
      return -std::numeric_limits<double>::infinity();
    return std::lgamma(a + 1) - std::lgamma(b + 1) - std::lgamma(a - b + 1);
  };
  const double ln_2n = n * std::log(2.0);
  double pass = 0;
  for (std::uint64_t k = 1; k < n; ++k) {
    const double pk = std::exp(ln_c(n, k) - ln_2n); // P(k jedynek)
    const double ln_total = ln_c(n, k);
    const double a = static_cast<double>(k) - 1, b = double(n - k) - 1;
    for (std::uint64_t v = 2; v <= n; ++v) {
      const double r = v / 2;
      double ln_count;
      if (v % 2 == 0) {
        ln_count = std::log(2.0) + ln_c(a, r - 1) + ln_c(b, r - 1);
      } else {
        const double x = ln_c(a, r) + ln_c(b, r - 1);
        const double y = ln_c(a, r - 1) + ln_c(b, r);
        const double hi = std::max(x, y);
        if (!std::isfinite(hi))
          continue;
        ln_count = hi + std::log(std::exp(x - hi) + std::exp(y - hi));
      }
      if (!std::isfinite(ln_count))
        continue;
      bool ok = false;
      if (nist_runs_p(n, k, v, ok) >= 0.01 && ok)
        pass += pk * std::exp(ln_count - ln_total);
    }
  }
  return pass;
}

} // namespace

RunsResult runs_test(const std::string &dataset,
                     const std::vector<Digest> &digests) {
  RunsResult r;
  r.dataset = dataset;
  r.digests = digests.size();
  r.run_len_ones.assign(MAX_RUN_LEN, 0);
  r.run_len_zeros.assign(MAX_RUN_LEN, 0);
  r.digest_runs_hist.assign(DIGEST_BITS + 1, 0);

  int prev = -1;
  std::uint64_t cur_len = 0;
  auto close_run = [&]() {
    if (prev < 0)
      return;
    auto &hist = prev ? r.run_len_ones : r.run_len_zeros;
    hist[std::min<std::uint64_t>(cur_len, MAX_RUN_LEN) - 1]++;
    r.longest_run = std::max(r.longest_run, cur_len);
  };

  for (const Digest &d : digests) {
    std::uint64_t d_ones = 0, d_runs = 1;
    for (std::size_t j = 0; j < DIGEST_BITS; ++j) {
      const int bit = static_cast<int>(get_bit(d.data(), j));
      d_ones += bit;
      if (j > 0 && bit != static_cast<int>(get_bit(d.data(), j - 1)))
        d_runs++;
      if (bit == prev) {
        cur_len++;
      } else {
        close_run();
        prev = bit;
        cur_len = 1;
        r.runs++;
      }
    }
    r.ones += d_ones;
    r.digest_runs_hist[d_runs]++;
    bool ok = false;
    const double p = nist_runs_p(DIGEST_BITS, d_ones, d_runs, ok);
    if (!ok)
      r.digest_prereq_fail++;
    else if (p >= 0.01)
      r.digest_pass++;
  }
  close_run();

  r.n_bits = static_cast<std::uint64_t>(digests.size()) * DIGEST_BITS;
  r.pi = static_cast<double>(r.ones) / r.n_bits;
  r.expected_runs = 2.0 * r.n_bits * r.pi * (1 - r.pi);
  r.p = nist_runs_p(r.n_bits, r.ones, r.runs, r.prerequisite_ok, &r.z);
  r.expected_longest_run = std::log2(static_cast<double>(r.n_bits)) + 1.0 / 3;

  // Dla losowego ciągu długość serii ma rozkład geometryczny: P(k) = 2^-k.
  auto expected_lengths = [](const std::vector<std::uint64_t> &hist) {
    double total = 0;
    for (auto c : hist)
      total += c;
    std::vector<double> e(MAX_RUN_LEN);
    for (std::size_t k = 1; k <= MAX_RUN_LEN; ++k)
      e[k - 1] = total * std::pow(0.5, k == MAX_RUN_LEN ? k - 1 : k);
    return e;
  };
  r.run_len_expected_ones = expected_lengths(r.run_len_ones);
  r.run_len_expected_zeros = expected_lengths(r.run_len_zeros);
  {
    Chi2Result a = chi2_gof(r.run_len_ones, r.run_len_expected_ones);
    Chi2Result b = chi2_gof(r.run_len_zeros, r.run_len_expected_zeros);
    r.run_len_fit.chi2 = a.chi2 + b.chi2;
    r.run_len_fit.df = a.df + b.df;
    r.run_len_fit.p =
        r.run_len_fit.df > 0 ? chi2_sf(r.run_len_fit.chi2, r.run_len_fit.df)
                             : 0.0;
  }

  // Liczba serii w 256 bitach = 1 + liczba zmian między sąsiednimi bitami,
  // a ta dla losowego skrótu ma rozkład B(255, 1/2).
  {
    std::vector<double> e(DIGEST_BITS + 1, 0.0);
    const auto pmf = binomial_half_pmf(DIGEST_BITS - 1);
    for (std::size_t t = 0; t < pmf.size(); ++t)
      e[t + 1] = pmf[t] * r.digests;
    r.digest_runs_fit = chi2_gof(r.digest_runs_hist, e);
  }

  const double m = static_cast<double>(r.digests);
  r.digest_pass_rate = r.digest_pass / m;
  r.pass_rate_expected = exact_runs_pass_probability(DIGEST_BITS);
  const double q = r.pass_rate_expected;
  const double margin = 3 * std::sqrt(q * (1 - q) / m);
  r.pass_rate_low = q - margin;
  r.pass_rate_high = std::min(1.0, q + margin);
  return r;
}

// ---------------------------------------------------------------------------

std::vector<TimingResult> timing_test(HashFunction &h,
                                      const std::vector<std::size_t> &sizes,
                                      std::size_t reps, std::uint64_t seed) {
  std::mt19937_64 rng(seed);
  Digest out;

  // Rozgrzewka (100 ms), aby procesor podniósł taktowanie przed pomiarami.
  {
    Bytes warm(1024, 0xA5);
    auto t0 = Clock::now();
    while (elapsed_ns(t0) < 100e6)
      h.hash(warm.data(), warm.size(), out.data());
  }

  std::vector<TimingResult> results;
  for (std::size_t size : sizes) {
    Bytes msg(size);
    for (auto &b : msg)
      b = static_cast<std::uint8_t>(rng());

    TimingResult r;
    r.size_bytes = size;
    // Każdy pomiar obejmuje ok. 1 MiB danych, aby był znacznie dłuższy niż
    // rozdzielczość zegara.
    r.iterations = std::max<std::size_t>(1, (std::size_t{1} << 20) / size);
    std::vector<double> samples;
    for (std::size_t rep = 0; rep < reps + 2; ++rep) {
      auto t0 = Clock::now();
      for (std::size_t it = 0; it < r.iterations; ++it) {
        h.hash(msg.data(), msg.size(), out.data());
        msg[0] ^= out[0]; // zależność danych - kompilator nie pominie pętli
      }
      const double ns = elapsed_ns(t0) / r.iterations;
      if (rep >= 2) // dwa pierwsze pomiary są rozgrzewkowe
        samples.push_back(ns);
    }
    r.per_hash_ns = summarize(samples);
    r.throughput_mib_s =
        (size / (1024.0 * 1024.0)) / (r.per_hash_ns.median * 1e-9);
    results.push_back(r);
  }
  return results;
}

std::vector<Digest> hash_dataset(HashFunction &h, const Dataset &ds,
                                 DatasetHashing &timing) {
  std::vector<Digest> digests(ds.size());
  auto t0 = Clock::now();
  for (std::size_t i = 0; i < ds.size(); ++i)
    h.hash(ds.msg(i), ds.msg_len(), digests[i].data());
  timing.total_ns = elapsed_ns(t0);
  timing.dataset = ds.id();
  timing.messages = ds.size();
  timing.msg_len = ds.msg_len();
  timing.mean_ns = timing.total_ns / ds.size();
  return digests;
}
