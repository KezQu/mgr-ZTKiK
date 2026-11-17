// Porównanie funkcji skrótu SHA-256, SHA3-256 i Ascon-Hash256 za pomocą
// testów statystycznych (odległość Hamminga, predykcja bitów, test serii)
// oraz pomiaru czasu haszowania. Wynik: plik JSON analizowany w plots.py.

#include "datasets.hpp"
#include "hash_function.hpp"
#include "options.hpp"
#include "results_json.hpp"
#include "stat_tests.hpp"

#include <cstdio>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {

void print_summary(const FunctionReport &f) {
  std::printf("\n== %s (%s)\n", f.name.c_str(), f.implementation.c_str());
  for (const auto &h : f.hamming)
    std::printf("  HD    %-10s średnia %.3f  sd %.3f  min %u  max %u  "
                "p(B(256,1/2)) %.3g  SAC max|p-0.5| %.4f p %.3g\n",
                h.dataset.c_str(), h.mean, h.stddev, h.min, h.max,
                h.binomial_fit.p, h.sac_max_dev, h.sac_chi2.p);
  for (const auto &p : f.prediction) {
    std::printf("  BITY  %-10s jedynki p %.3g max|z| %.2f |", p.dataset.c_str(),
                p.ones_chi2.p, p.ones_max_abs_z);
    for (const auto &pr : p.predictors)
      std::printf(" %s %.4f/%.4f", pr.name.c_str(), pr.mean_accuracy,
                  pr.max_accuracy);
    std::printf("\n");
  }
  for (const auto &r : f.runs)
    std::printf("  SERIE %-10s V %llu (ocz. %.0f) p %.3g  długości p %.3g  "
                "skróty: zaliczone %.4f (ocz. %.4f, [%.4f, %.4f])\n",
                r.dataset.c_str(), static_cast<unsigned long long>(r.runs),
                r.expected_runs, r.p, r.run_len_fit.p, r.digest_pass_rate,
                r.pass_rate_expected, r.pass_rate_low, r.pass_rate_high);
  for (const auto &t : f.timing)
    std::printf("  CZAS  %8zu B  mediana %12.1f ns  %9.1f MiB/s\n",
                t.size_bytes, t.per_hash_ns.median, t.throughput_mib_s);
  std::fflush(stdout);
}

} // namespace

int main(int argc, char **argv) {
  try {
    const Options opt = parse_args(argc, argv);
    auto hashes = make_hash_functions(opt.control);
    self_test(hashes);
    std::cerr << "Self-test wektorów testowych: OK\n";

    const Dataset random_ds =
        make_random_dataset(opt.samples, opt.msg_len, opt.seed);
    const Dataset counter_ds = make_counter_dataset(opt.samples, opt.msg_len);
    const Dataset low_weight_ds = make_low_weight_dataset(opt.msg_len);
    const std::vector<const Dataset *> datasets = {&random_ds, &counter_ds,
                                                   &low_weight_ds};

    std::vector<FunctionReport> reports;
    for (auto &h : hashes) {
      std::cerr << "Testowanie " << h->name() << "...\n";
      FunctionReport f;
      f.name = h->name();
      f.implementation = h->implementation();
      f.cryptographic = h->is_cryptographic();

      // Czas haszowania jest mierzony przed testami statystycznymi, gdy
      // procesor nie jest jeszcze obciążony długotrwale.
      if (!opt.skip_timing)
        f.timing = timing_test(*h, opt.sizes, opt.reps, opt.seed);

      f.hamming.push_back(hamming_test(*h, random_ds, opt.avalanche));
      f.hamming.push_back(hamming_test(*h, counter_ds, opt.avalanche));

      for (const Dataset *ds : datasets) {
        DatasetHashing timing;
        const auto digests = hash_dataset(*h, *ds, timing);
        f.hashing.push_back(timing);
        f.prediction.push_back(prediction_test(*ds, digests));
        f.runs.push_back(runs_test(ds->id(), digests));
      }
      print_summary(f);
      reports.push_back(std::move(f));
    }

    std::ofstream out(opt.out);
    if (!out)
      throw std::runtime_error("nie można otworzyć pliku " + opt.out);
    out << results_to_json(opt, datasets, reports);
    std::cerr << "\nZapisano wyniki do " << opt.out << "\n";
  } catch (const std::exception &e) {
    std::cerr << "Błąd: " << e.what() << "\n";
    return 1;
  }
  return 0;
}
