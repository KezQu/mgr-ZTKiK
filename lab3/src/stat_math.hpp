// Funkcje rozkładów potrzebne do wyznaczania p-wartości testów.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

// Regularyzowana górna niekompletna funkcja gamma Q(a, x) (igamc w NIST
// SP 800-22).
double igamc(double a, double x);

// P(X >= x) dla rozkładu chi-kwadrat o df stopniach swobody.
double chi2_sf(double x, double df);

// Dwustronna p-wartość dla statystyki z ~ N(0, 1).
double normal_two_sided_p(double z);

// Jednostronna p-wartość P(Z >= z) dla Z ~ N(0, 1).
double normal_upper_p(double z);

// Prawdopodobieństwa rozkładu dwumianowego B(n, 1/2) dla k = 0..n.
std::vector<double> binomial_half_pmf(std::size_t n);

struct Chi2Result {
  double chi2 = 0;
  double df = 0;
  double p = 1;
};

// Test zgodności chi-kwadrat histogramu z rozkładem oczekiwanym (wartości
// oczekiwane w liczbach zliczeń). Sąsiednie przedziały są łączone tak, aby
// każdy miał wartość oczekiwaną >= min_expected.
Chi2Result chi2_gof(const std::vector<std::uint64_t> &observed,
                    const std::vector<double> &expected,
                    double min_expected = 5.0);

struct Summary {
  std::size_t n = 0;
  double mean = 0, median = 0, p95 = 0, min = 0, max = 0, stddev = 0;
};

Summary summarize(std::vector<double> v);
