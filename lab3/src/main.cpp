#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

#include "datasets.hpp"
#include "hash_function.hpp"
#include "stat_tests.hpp"

namespace {

struct Options {
  std::size_t count = 100000;
  std::size_t msg_len = 32;
  std::uint64_t seed = 20261120;
  std::string out = "results.json";
};

Options parse_args(int argc, char **argv) {
  Options o;
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    auto next = [&]() -> std::string {
      if (i + 1 >= argc)
        throw std::runtime_error("brak wartości dla " + a);
      return argv[++i];
    };
    if (a == "--count")
      o.count = std::stoul(next());
    else if (a == "--len")
      o.msg_len = std::stoul(next());
    else if (a == "--seed")
      o.seed = std::stoull(next());
    else if (a == "--out")
      o.out = next();
    else {
      std::cout
          << "Użycie: " << argv[0]
          << " [--count N] [--len BAJTY] [--seed S] [--out results.json]\n";
      std::exit(a == "--help" || a == "-h" ? 0 : 1);
    }
  }
  return o;
}

std::string hex(const Bytes &b) {
  std::ostringstream s;
  for (auto x : b)
    s << std::hex << std::setw(2) << std::setfill('0') << int(x);
  return s.str();
}

void self_check(std::vector<std::unique_ptr<HashFunction>> &hs) {
  const char *expected[] = {
      "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
      "a7ffc6f8bf1ed76651c14756a061d662f580ff4de43b49fa82d80a4b80f8434a",
      "0b3be5850f2f6b98caf29f8fdea89b64a1fa70aa249b8f839bd53baa304d92b2",
  };
  for (std::size_t i = 0; i < hs.size(); ++i) {
    std::string got = hex(hs[i]->hash(Bytes{}));
    if (got != expected[i])
      throw std::runtime_error("Błędny skrót " + hs[i]->name() + ": " + got);
  }
}

std::vector<Bytes> hash_all(HashFunction &h, const std::vector<Bytes> &msgs,
                            double &ns_per_hash) {
  std::vector<Bytes> out(msgs.size(), Bytes(h.digest_size()));
  auto t0 = std::chrono::steady_clock::now();
  for (std::size_t i = 0; i < msgs.size(); ++i)
    h.hash(msgs[i].data(), msgs[i].size(), out[i].data());
  auto t1 = std::chrono::steady_clock::now();
  ns_per_hash =
      std::chrono::duration<double, std::nano>(t1 - t0).count() / msgs.size();
  return out;
}

double throughput_mib_s(HashFunction &h, std::size_t size = 16u << 20) {
  Bytes buf(size, 0xA5), out(h.digest_size());
  double best = 0;
  for (int rep = 0; rep < 3; ++rep) {
    auto t0 = std::chrono::steady_clock::now();
    h.hash(buf.data(), buf.size(), out.data());
    auto t1 = std::chrono::steady_clock::now();
    best = std::max(best, (size / 1048576.0) /
                              std::chrono::duration<double>(t1 - t0).count());
  }
  return best;
}

template <typename T> std::string json_array(const std::vector<T> &v) {
  std::ostringstream s;
  s << std::setprecision(8) << '[';
  for (std::size_t i = 0; i < v.size(); ++i)
    s << (i ? "," : "") << v[i];
  s << ']';
  return s.str();
}

std::string json(const HammingResult &r) {
  std::ostringstream s;
  s << std::setprecision(10) << "{\"mean\":" << r.mean << ",\"sd\":" << r.sd
    << ",\"expected\":" << r.expected << ",\"z\":" << r.z
    << ",\"pass\":" << (r.pass ? "true" : "false")
    << ",\"histogram\":" << json_array(r.histogram) << '}';
  return s.str();
}

std::string json(const BitPredictionResult &r) {
  std::ostringstream s;
  s << std::setprecision(10) << "{\"failed_positions\":" << r.failed_positions
    << ",\"max_abs_z\":" << r.max_abs_z << ",\"po1\":" << json_array(r.po1)
    << ",\"z\":" << json_array(r.z) << '}';
  return s.str();
}

std::string json(const RunsResult &r) {
  std::ostringstream s;
  s << std::setprecision(10) << "{\"mean_runs\":" << r.mean_runs
    << ",\"mean_z\":" << r.mean_z << ",\"sd_z\":" << r.sd_z
    << ",\"rejected\":" << r.rejected
    << ",\"rejected_fraction\":" << r.rejected_fraction
    << ",\"hist_min\":" << r.hist_min << ",\"hist_step\":" << r.hist_step
    << ",\"z_histogram\":" << json_array(r.z_histogram) << '}';
  return s.str();
}

const char *verdict(bool pass) { return pass ? "ZDANY" : "NIEZDANY"; }

} // namespace

int main(int argc, char **argv) try {
  Options opt = parse_args(argc, argv);
  auto hashes = make_hash_functions();
  self_check(hashes);

  std::cout << "Generowanie zestawów: " << opt.count << " wiadomości po "
            << opt.msg_len
            << " B (A: losowe, B: A z jednym odwróconym bitem), seed="
            << opt.seed << "\n\n";
  Datasets ds = make_datasets(opt.count, opt.msg_len, opt.seed);

  std::ofstream js(opt.out);
  js << "{\"count\":" << opt.count << ",\"msg_len\":" << opt.msg_len
     << ",\"seed\":" << opt.seed << ",\"z_crit\":" << std::setprecision(10)
     << Z_CRIT << ",\"hashes\":[";

  for (std::size_t k = 0; k < hashes.size(); ++k) {
    HashFunction &h = *hashes[k];
    double ns_a = 0, ns_b = 0;
    auto da = hash_all(h, ds.random, ns_a);
    auto db = hash_all(h, ds.flipped, ns_b);
    double mibs = throughput_mib_s(h);

    HammingResult hd_msg{};
    bool hd_msg_valid = h.digest_size() == opt.msg_len;
    if (hd_msg_valid) {
      hd_msg = hamming_test(ds.random, da);
    }
    HammingResult hd_pair = hamming_test(da, db);
    BitPredictionResult bp_a = bit_prediction_test(da),
                        bp_b = bit_prediction_test(db);
    RunsResult rn_a = runs_test(da), rn_b = runs_test(db);

    const std::size_t n = h.digest_size() * 8;
    std::cout << std::fixed << std::setprecision(4) << "=== " << h.name()
              << " (n = " << n << " bitów) ===\n"
              << "Wydajność: " << (ns_a + ns_b) / 2 << " ns/skrót ("
              << opt.msg_len << " B), " << std::setprecision(1) << mibs
              << " MiB/s (16 MiB)\n"
              << std::setprecision(4);
    if (hd_msg_valid) {
      std::cout << "HD(m, H(m)):       średnia=" << hd_msg.mean
                << " sd=" << hd_msg.sd << " Z=" << hd_msg.z << " -> "
                << verdict(hd_msg.pass) << '\n';
    }
    std::cout << "HD(H(m), H(m')):   średnia=" << hd_pair.mean
              << " sd=" << hd_pair.sd << " Z=" << hd_pair.z << " -> "
              << verdict(hd_pair.pass) << '\n'
              << "Predykcja bitów A: pozycje |Z|>Z0.975: "
              << bp_a.failed_positions << '/' << n << " (oczekiwane ~"
              << 0.05 * n << "), max|Z|=" << bp_a.max_abs_z << '\n'
              << "Predykcja bitów B: pozycje |Z|>Z0.975: "
              << bp_b.failed_positions << '/' << n
              << ", max|Z|=" << bp_b.max_abs_z << '\n'
              << "Test serii A:      odrzucone H0: " << rn_a.rejected << " ("
              << 100 * rn_a.rejected_fraction << "%), śr. R=" << rn_a.mean_runs
              << " śr. Z=" << rn_a.mean_z << '\n'
              << "Test serii B:      odrzucone H0: " << rn_b.rejected << " ("
              << 100 * rn_b.rejected_fraction << "%), śr. R=" << rn_b.mean_runs
              << " śr. Z=" << rn_b.mean_z << "\n\n";

    js << (k ? "," : "") << "{\"name\":\"" << h.name() << "\",\"bits\":" << n
       << ",\"ns_per_hash\":" << (ns_a + ns_b) / 2
       << ",\"throughput_mib_s\":" << mibs
       << ",\"hamming_msg\":" << (hd_msg_valid ? json(hd_msg) : "null")
       << ",\"hamming_pair\":" << json(hd_pair)
       << ",\"bit_prediction_a\":" << json(bp_a)
       << ",\"bit_prediction_b\":" << json(bp_b) << ",\"runs_a\":" << json(rn_a)
       << ",\"runs_b\":" << json(rn_b) << '}';
  }
  js << "]}\n";
  std::cout << "Zapisano: " << opt.out << '\n';
  return 0;
} catch (const std::exception &e) {
  std::cerr << "Błąd: " << e.what() << '\n';
  return 1;
}
