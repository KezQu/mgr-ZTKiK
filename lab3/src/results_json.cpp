#include "results_json.hpp"

#include <openssl/crypto.h>

#include <cmath>
#include <ctime>
#include <sstream>

namespace {

// Minimalny generator JSON: pola obiektu dopisywane kolejno metodą field().
class JsonObject {
public:
  template <typename T> JsonObject &field(const std::string &key, const T &v) {
    os_ << (first_ ? "" : ", ") << '"' << key << "\": " << value(v);
    first_ = false;
    return *this;
  }
  std::string str() const { return "{" + os_.str() + "}"; }

  static std::string value(const std::string &s) {
    std::string out = "\"";
    for (char c : s) {
      if (c == '"' || c == '\\')
        out += '\\';
      out += c;
    }
    return out + "\"";
  }
  static std::string value(const char *s) { return value(std::string(s)); }
  static std::string value(bool b) { return b ? "true" : "false"; }
  static std::string value(double d) {
    if (!std::isfinite(d))
      return "null";
    std::ostringstream os;
    os.precision(12);
    os << d;
    return os.str();
  }
  template <typename T>
  static std::enable_if_t<std::is_integral_v<T>, std::string> value(T v) {
    return std::to_string(v);
  }
  static std::string value(const JsonObject &o) { return o.str(); }
  template <typename T> static std::string value(const std::vector<T> &v) {
    std::string out = "[";
    for (std::size_t i = 0; i < v.size(); ++i)
      out += (i ? ", " : "") + value(v[i]);
    return out + "]";
  }

private:
  std::ostringstream os_;
  bool first_ = true;
};

JsonObject chi2_json(const Chi2Result &c) {
  JsonObject o;
  o.field("chi2", c.chi2).field("df", c.df).field("p", c.p);
  return o;
}

JsonObject summary_json(const Summary &s) {
  JsonObject o;
  o.field("n", s.n)
      .field("mean_ns", s.mean)
      .field("median_ns", s.median)
      .field("p95_ns", s.p95)
      .field("min_ns", s.min)
      .field("max_ns", s.max)
      .field("stddev_ns", s.stddev);
  return o;
}

JsonObject hamming_json(const HammingResult &r) {
  JsonObject sac;
  sac.field("max_dev", r.sac_max_dev)
      .field("mean_abs_dev", r.sac_mean_abs_dev)
      .field("chi2", chi2_json(r.sac_chi2))
      .field("cells_over_3_29", r.sac_cells_over_3_29)
      .field("z_hist_edges", r.sac_z_hist_edges)
      .field("z_hist", r.sac_z_hist)
      .field("flip_by_output_bit", r.sac_flip_by_output_bit);
  JsonObject o;
  o.field("dataset", r.dataset)
      .field("base_messages", r.base_messages)
      .field("input_bits", r.input_bits)
      .field("pairs", r.pairs)
      .field("mean", r.mean)
      .field("stddev", r.stddev)
      .field("min", r.min)
      .field("max", r.max)
      .field("histogram", r.histogram)
      .field("binomial_fit", chi2_json(r.binomial_fit))
      .field("sac", sac);
  return o;
}

JsonObject prediction_json(const PredictionResult &r) {
  std::vector<JsonObject> preds;
  for (const auto &p : r.predictors) {
    JsonObject o;
    o.field("name", p.name)
        .field("mean_accuracy", p.mean_accuracy)
        .field("max_accuracy", p.max_accuracy)
        .field("best_position", p.best_position)
        .field("p_mean", p.p_mean)
        .field("p_max", p.p_max)
        .field("accuracy", p.accuracy);
    preds.push_back(std::move(o));
  }
  JsonObject o;
  o.field("dataset", r.dataset)
      .field("samples", r.samples)
      .field("train", r.train)
      .field("test", r.test)
      .field("ones_fraction", r.ones_fraction)
      .field("ones_chi2", chi2_json(r.ones_chi2))
      .field("ones_max_abs_z", r.ones_max_abs_z)
      .field("predictors", preds);
  return o;
}

JsonObject runs_json(const RunsResult &r) {
  JsonObject stream, lengths, digest;
  stream.field("n_bits", r.n_bits)
      .field("ones", r.ones)
      .field("pi", r.pi)
      .field("prerequisite_ok", r.prerequisite_ok)
      .field("runs", r.runs)
      .field("expected_runs", r.expected_runs)
      .field("z", r.z)
      .field("p", r.p)
      .field("longest_run", r.longest_run)
      .field("expected_longest_run", r.expected_longest_run);
  lengths.field("ones", r.run_len_ones)
      .field("zeros", r.run_len_zeros)
      .field("expected_ones", r.run_len_expected_ones)
      .field("expected_zeros", r.run_len_expected_zeros)
      .field("fit", chi2_json(r.run_len_fit));
  digest.field("count", r.digests)
      .field("pass", r.digest_pass)
      .field("prereq_fail", r.digest_prereq_fail)
      .field("pass_rate", r.digest_pass_rate)
      .field("pass_rate_expected", r.pass_rate_expected)
      .field("pass_rate_low", r.pass_rate_low)
      .field("pass_rate_high", r.pass_rate_high)
      .field("runs_hist", r.digest_runs_hist)
      .field("runs_fit", chi2_json(r.digest_runs_fit));
  JsonObject o;
  o.field("dataset", r.dataset)
      .field("stream", stream)
      .field("run_lengths", lengths)
      .field("per_digest", digest);
  return o;
}

template <typename T, typename F>
std::vector<JsonObject> map_json(const std::vector<T> &v, F f) {
  std::vector<JsonObject> out;
  for (const auto &x : v)
    out.push_back(f(x));
  return out;
}

std::string timestamp() {
  std::time_t now = std::time(nullptr);
  char ts[64];
  std::strftime(ts, sizeof(ts), "%Y-%m-%dT%H:%M:%S%z", std::localtime(&now));
  return ts;
}

} // namespace

std::string results_to_json(const Options &opt,
                            const std::vector<const Dataset *> &datasets,
                            const std::vector<FunctionReport> &functions) {
  JsonObject meta;
  meta.field("timestamp", timestamp())
      .field("compiler", std::string("g++ ") + __VERSION__)
      .field("cplusplus", static_cast<long>(__cplusplus))
      .field("openssl", OpenSSL_version(OPENSSL_VERSION))
      .field("seed", opt.seed)
      .field("msg_len", opt.msg_len)
      .field("avalanche_base_messages", opt.avalanche)
      .field("timing_reps", opt.reps)
      .field("clock", "std::chrono::steady_clock");

  auto ds_json = [](const Dataset *d) {
    JsonObject o;
    o.field("id", d->id())
        .field("description", d->description())
        .field("messages", d->size())
        .field("msg_len", d->msg_len());
    return o;
  };

  std::string out = "{\n  \"meta\": " + meta.str() + ",\n  \"datasets\": " +
                    JsonObject::value(map_json(datasets, ds_json)) +
                    ",\n  \"functions\": [";
  for (std::size_t i = 0; i < functions.size(); ++i) {
    const FunctionReport &f = functions[i];
    auto hashing = map_json(f.hashing, [](const DatasetHashing &h) {
      JsonObject o;
      o.field("dataset", h.dataset)
          .field("messages", h.messages)
          .field("msg_len", h.msg_len)
          .field("total_ns", h.total_ns)
          .field("mean_ns", h.mean_ns);
      return o;
    });
    auto timing = map_json(f.timing, [](const TimingResult &t) {
      JsonObject o;
      o.field("size_bytes", t.size_bytes)
          .field("iterations", t.iterations)
          .field("per_hash", summary_json(t.per_hash_ns))
          .field("throughput_mib_s", t.throughput_mib_s);
      return o;
    });
    JsonObject o;
    o.field("name", f.name)
        .field("implementation", f.implementation)
        .field("cryptographic", f.cryptographic)
        .field("dataset_hashing", hashing)
        .field("hamming", map_json(f.hamming, hamming_json))
        .field("prediction", map_json(f.prediction, prediction_json))
        .field("runs", map_json(f.runs, runs_json))
        .field("timing", timing);
    out += (i ? ",\n    " : "\n    ") + o.str();
  }
  return out + "\n  ]\n}\n";
}
