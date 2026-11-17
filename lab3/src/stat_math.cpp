#include "stat_math.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace {

constexpr int MAX_ITER = 10'000'000;
constexpr double EPS = 1e-15;
constexpr double TINY = 1e-300;

// Szereg dla P(a, x), zbieżny dla x < a + 1.
double gamma_p_series(double a, double x) {
  double ap = a, sum = 1.0 / a, del = sum;
  for (int n = 0; n < MAX_ITER; ++n) {
    ap += 1.0;
    del *= x / ap;
    sum += del;
    if (std::fabs(del) < std::fabs(sum) * EPS)
      break;
  }
  return sum * std::exp(-x + a * std::log(x) - std::lgamma(a));
}

// Ułamek łańcuchowy (metoda Lentza) dla Q(a, x), zbieżny dla x >= a + 1.
double gamma_q_cont_frac(double a, double x) {
  double b = x + 1.0 - a, c = 1.0 / TINY, d = 1.0 / b, h = d;
  for (int i = 1; i < MAX_ITER; ++i) {
    double an = -i * (i - a);
    b += 2.0;
    d = an * d + b;
    if (std::fabs(d) < TINY)
      d = TINY;
    c = b + an / c;
    if (std::fabs(c) < TINY)
      c = TINY;
    d = 1.0 / d;
    double del = d * c;
    h *= del;
    if (std::fabs(del - 1.0) < EPS)
      break;
  }
  return std::exp(-x + a * std::log(x) - std::lgamma(a)) * h;
}

} // namespace

double igamc(double a, double x) {
  if (x <= 0)
    return 1.0;
  if (x < a + 1.0)
    return std::clamp(1.0 - gamma_p_series(a, x), 0.0, 1.0);
  return std::clamp(gamma_q_cont_frac(a, x), 0.0, 1.0);
}

double chi2_sf(double x, double df) { return igamc(df / 2.0, x / 2.0); }

double normal_two_sided_p(double z) {
  return std::erfc(std::fabs(z) / std::sqrt(2.0));
}

double normal_upper_p(double z) { return 0.5 * std::erfc(z / std::sqrt(2.0)); }

std::vector<double> binomial_half_pmf(std::size_t n) {
  std::vector<double> p(n + 1);
  const double ln_norm = std::lgamma(n + 1.0) - n * std::log(2.0);
  for (std::size_t k = 0; k <= n; ++k)
    p[k] = std::exp(ln_norm - std::lgamma(k + 1.0) - std::lgamma(n - k + 1.0));
  return p;
}

Chi2Result chi2_gof(const std::vector<std::uint64_t> &observed,
                    const std::vector<double> &expected, double min_expected) {
  if (observed.size() != expected.size())
    throw std::invalid_argument("chi2_gof: różne długości wektorów");

  std::vector<double> obs_bins, exp_bins;
  double o = 0, e = 0;
  for (std::size_t i = 0; i < observed.size(); ++i) {
    o += static_cast<double>(observed[i]);
    e += expected[i];
    if (e >= min_expected) {
      obs_bins.push_back(o);
      exp_bins.push_back(e);
      o = e = 0;
    }
  }
  if (e > 0 || o > 0) {
    if (exp_bins.empty()) {
      obs_bins.push_back(o);
      exp_bins.push_back(e);
    } else {
      obs_bins.back() += o;
      exp_bins.back() += e;
    }
  }

  Chi2Result r;
  if (exp_bins.size() < 2)
    return r;
  for (std::size_t i = 0; i < exp_bins.size(); ++i) {
    double diff = obs_bins[i] - exp_bins[i];
    r.chi2 += exp_bins[i] > 0 ? diff * diff / exp_bins[i]
                              : std::numeric_limits<double>::infinity();
  }
  r.df = static_cast<double>(exp_bins.size() - 1);
  r.p = std::isfinite(r.chi2) ? chi2_sf(r.chi2, r.df) : 0.0;
  return r;
}

Summary summarize(std::vector<double> v) {
  Summary s;
  s.n = v.size();
  if (v.empty())
    return s;
  std::sort(v.begin(), v.end());
  s.min = v.front();
  s.max = v.back();
  s.mean = std::accumulate(v.begin(), v.end(), 0.0) / v.size();
  s.median = v.size() % 2 ? v[v.size() / 2]
                          : (v[v.size() / 2 - 1] + v[v.size() / 2]) / 2;
  s.p95 = v[std::min(v.size() - 1,
                     static_cast<std::size_t>(std::ceil(0.95 * v.size())) - 1)];
  double sq = 0;
  for (double x : v)
    sq += (x - s.mean) * (x - s.mean);
  s.stddev = v.size() > 1 ? std::sqrt(sq / (v.size() - 1)) : 0;
  return s;
}
