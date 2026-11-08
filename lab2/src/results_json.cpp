#include "results_json.hpp"

#include <openssl/crypto.h>
#include <openssl/opensslv.h>

#include <ctime>
#include <sstream>

namespace {

std::string escape(const std::string &s) {
  std::string out;
  for (char c : s) {
    switch (c) {
    case '"':
      out += "\\\"";
      break;
    case '\\':
      out += "\\\\";
      break;
    case '\n':
      out += "\\n";
      break;
    default:
      out += c;
    }
  }
  return out;
}

std::string stats_json(const Stats &s) {
  std::ostringstream os;
  os.precision(17);
  os << "{\"n\": " << s.n << ", \"mean_ns\": " << s.mean
     << ", \"median_ns\": " << s.median << ", \"p95_ns\": " << s.p95
     << ", \"min_ns\": " << s.min << ", \"max_ns\": " << s.max
     << ", \"stddev_ns\": " << s.stddev << ", \"total_ns\": " << s.total << "}";
  return os.str();
}

std::string samples_json(const std::vector<double> &v) {
  std::ostringstream os;
  os.precision(12);
  os << "[";
  for (std::size_t i = 0; i < v.size(); ++i)
    os << (i ? ", " : "") << v[i];
  os << "]";
  return os.str();
}

std::string timestamp() {
  std::time_t now = std::time(nullptr);
  char ts[64];
  std::strftime(ts, sizeof(ts), "%Y-%m-%dT%H:%M:%S%z", std::localtime(&now));
  return ts;
}

std::string meta_json(const Options &opt) {
  std::ostringstream os;
  os << "{\"timestamp\": \"" << timestamp() << "\", \"compiler\": \""
     << escape(std::string("g++ ") + __VERSION__)
     << "\", \"cplusplus\": " << __cplusplus << ", \"openssl_runtime\": \""
     << escape(OpenSSL_version(OPENSSL_VERSION))
     << "\", \"openssl_headers\": \"" << OPENSSL_VERSION_TEXT
     << "\", \"reps\": " << opt.reps << ", \"warmup\": " << opt.warmup
     << ", \"clock\": \"std::chrono::steady_clock\"}";
  return os.str();
}

std::string keygen_json(const KeygenResult &r) {
  std::ostringstream os;
  os.precision(17);
  os << "{\"algorithm\": \"" << r.algorithm << "\", \"family\": \"" << r.family
     << "\", \"key_bits\": " << r.key_bits << ", \"count\": " << r.count
     << ", \"series_wall_ns\": " << r.series_wall_ns
     << ", \"per_key\": " << stats_json(r.per_key) << "}";
  return os.str();
}

std::string cipher_json(const CipherResult &r) {
  std::ostringstream os;
  os << "{\"algorithm\": \"" << r.algorithm << "\", \"family\": \"" << r.family
     << "\", \"mode\": \"" << escape(r.mode)
     << "\", \"key_bits\": " << r.key_bits
     << ", \"size_bytes\": " << r.size_bytes << ", \"warmup\": " << r.warmup
     << ",\n     \"encrypt\": " << stats_json(r.encrypt)
     << ",\n     \"decrypt\": " << stats_json(r.decrypt)
     << ",\n     \"encrypt_samples_ns\": " << samples_json(r.encrypt_samples_ns)
     << ",\n     \"decrypt_samples_ns\": " << samples_json(r.decrypt_samples_ns)
     << "}";
  return os.str();
}

template <typename T, typename ToJson>
std::string array_json(const std::vector<T> &items, ToJson to_json) {
  if (items.empty())
    return "[]";
  std::string out = "[\n";
  for (std::size_t i = 0; i < items.size(); ++i)
    out += (i ? ",\n    " : "    ") + to_json(items[i]);
  return out + "\n  ]";
}

} // namespace

std::string results_to_json(const Options &opt,
                            const std::vector<KeygenResult> &keygen,
                            const std::vector<CipherResult> &cipher) {
  return "{\n  \"meta\": " + meta_json(opt) + ",\n" +
         "  \"keygen\": " + array_json(keygen, keygen_json) + ",\n" +
         "  \"cipher\": " + array_json(cipher, cipher_json) + "\n}\n";
}
