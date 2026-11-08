#include "affine.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <iostream>
#include <numeric>
#include <string>
#include <tuple>

namespace affine {

int mod26(int x) { return ((x % 26) + 26) % 26; }

std::string clean(const std::string &text) {
  std::string result;
  for (unsigned char c : text) {
    char u = static_cast<char>(std::toupper(c));
    if (u >= 'A' && u <= 'Z')
      result += u;
  }
  return result;
}

int inverse(int a, int m) {
  int t = 0, new_t = 1, r = m, new_r = ((a % m) + m) % m;
  while (new_r != 0) {
    int q = r / new_r;
    std::tie(t, new_t) = std::make_pair(new_t, t - q * new_t);
    std::tie(r, new_r) = std::make_pair(new_r, r - q * new_r);
  }
  if (r != 1)
    return -1;
  return ((t % m) + m) % m;
}

std::string encrypt(const std::string &text, int a, int b) {
  std::string result;
  for (char c : clean(text))
    result += kAlphabet[mod26(a * (c - 'A') + b)];
  return result;
}

std::string decrypt(const std::string &ciphertext, int a, int b) {
  int a_inv = inverse(a);
  std::string result;
  for (char c : ciphertext)
    result += static_cast<char>('a' + mod26(a_inv * ((c - 'A') - b)));
  return result;
}

double english_score(const std::string &text) {
  if (text.empty())
    return 0.0;
  double sum = 0.0;
  for (char c : text)
    sum += kLettersFreq[std::toupper(static_cast<unsigned char>(c)) - 'A'];
  return sum / text.size();
}

std::vector<std::pair<int, int>> solve_system(int x1, int y1, int x2, int y2) {
  int dx = mod26(x1 - x2), dy = mod26(y1 - y2);
  int g = std::gcd(dx, 26);
  if (dy % g != 0)
    return {};
  int m = 26 / g;
  int a0 = (m == 1) ? 0 : ((dy / g) * inverse(dx / g, m)) % m;
  std::vector<std::pair<int, int>> keys;
  for (int a = a0; a < 26; a += m)
    keys.emplace_back(a, mod26(y1 - a * x1));
  return keys;
}

LetterCounts count_letters(const std::string &ciphertext) {
  LetterCounts counts{};
  for (char c : ciphertext)
    counts[c - 'A']++;
  return counts;
}

void print_histogram(const LetterCounts &counts) {
  std::cout << "Histogram:";
  for (int i = 0; i < 26; ++i)
    if (counts[i])
      std::cout << ' ' << kAlphabet[i] << ':' << counts[i];
  std::cout << "\n";
  for (int i = 0; i < 26; ++i)
    if (counts[i])
      std::cout << "  " << kAlphabet[i] << " | " << std::string(counts[i], '#')
                << ' ' << counts[i] << "\n";
}

std::vector<int> most_frequent_cipher_letters(const LetterCounts &counts,
                                              std::size_t n) {
  std::vector<int> letters(26);
  std::iota(letters.begin(), letters.end(), 0);
  std::stable_sort(letters.begin(), letters.end(),
                   [&](int x, int y) { return counts[x] > counts[y]; });
  letters.resize(n);
  return letters;
}

std::vector<int> most_frequent_english_letters(std::size_t n) {
  std::vector<int> letters(26);
  std::iota(letters.begin(), letters.end(), 0);
  std::stable_sort(letters.begin(), letters.end(), [](int x, int y) {
    return kLettersFreq[x] > kLettersFreq[y];
  });
  letters.resize(n);
  return letters;
}

void print_top_letters(const std::vector<int> &cipher_top,
                       const std::vector<int> &plain_top) {
  std::cout << "Najczestsze w szyfrogramie:";
  for (int c : cipher_top)
    std::cout << ' ' << kAlphabet[c];
  std::cout << "   w angielskim:";
  for (int c : plain_top)
    std::cout << ' ' << static_cast<char>('a' + c);
  std::cout << "\n\n";
}

std::vector<Hypothesis>
generate_hypotheses(const std::vector<int> &plain_top,
                    const std::vector<int> &cipher_top) {
  std::vector<Hypothesis> hypotheses;
  for (size_t i = 0; i < plain_top.size(); ++i)
    for (size_t j = i + 1; j < plain_top.size(); ++j)
      for (int y1 : cipher_top)
        for (int y2 : cipher_top)
          if (y1 != y2)
            hypotheses.push_back({plain_top[i], y1, plain_top[j], y2});
  return hypotheses;
}

std::string describe(const Hypothesis &h) {
  return std::string(1, kAlphabet[h.y1]) + "=" + static_cast<char>('a' + h.x1) +
         ", " + kAlphabet[h.y2] + "=" + static_cast<char>('a' + h.x2);
}

KeyStatus test_key(const std::string &ciphertext, const std::string &label,
                   int a, int b, double threshold, Result &res) {
  int g = std::gcd(a, 26);
  if (g != 1) {
    std::cout << label << ": (a, b) = (" << a << ", " << b
              << ") -> NIEDOPUSZCZALNY, NWD(" << a << ", 26) = " << g << "\n";
    res.ineffective.push_back({a, b, "niedopuszczalny"});
    return KeyStatus::Inadmissible;
  }
  for (const auto &c : res.candidates)
    if (c.a == a && c.b == b) {
      std::cout << label << ": (a, b) = (" << a << ", " << b
                << ") -> juz sprawdzony\n";
      return KeyStatus::Duplicate;
    }
  std::string plaintext = decrypt(ciphertext, a, b);
  double M = english_score(plaintext);
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.3f", M);
  std::cout << label << ": (a, b) = (" << a << ", " << b << ") -> "
            << plaintext.substr(0, 40) << "...  M = " << buf << "\n";
  res.candidates.push_back({a, b, M, plaintext});
  if (M >= threshold)
    return KeyStatus::Accepted;
  res.ineffective.push_back({a, b, "belkot"});
  return KeyStatus::Rejected;
}

void choose_best_key(Result &res, double threshold) {
  const Candidate *best = nullptr;
  for (const auto &c : res.candidates)
    if (c.score >= threshold && (!best || c.score > best->score))
      best = &c;
  if (!best)
    return;
  res.key = std::make_pair(best->a, best->b);
  res.plaintext = best->plaintext;
  for (const auto &c : res.candidates)
    if (&c != best && c.score >= threshold)
      res.ineffective.push_back({c.a, c.b, "nizszy M"});
}

Result cryptanalysis(const std::string &ciphertext, double threshold,
                     int extra_tries) {
  LetterCounts counts = count_letters(ciphertext);
  print_histogram(counts);

  auto cipher_top = most_frequent_cipher_letters(counts);
  auto plain_top = most_frequent_english_letters();
  print_top_letters(cipher_top, plain_top);

  Result res;
  bool found = false;
  int remaining = extra_tries;
  for (const auto &h : generate_hypotheses(plain_top, cipher_top)) {
    if (found && remaining == 0)
      break;
    std::string label = describe(h);
    auto keys = solve_system(h.x1, h.y1, h.x2, h.y2);
    if (keys.empty()) {
      std::cout << label << ": uklad sprzeczny\n";
      continue;
    }
    for (auto [a, b] : keys) {
      if (found && remaining == 0)
        break;
      KeyStatus status = test_key(ciphertext, label, a, b, threshold, res);
      bool tested =
          status == KeyStatus::Accepted || status == KeyStatus::Rejected;
      if (found && tested && remaining > 0)
        --remaining;
      if (!found && status == KeyStatus::Accepted) {
        found = true;
        if (extra_tries != 0)
          std::cout << "--- klucz spelnia prog, kontynuacja ("
                    << (extra_tries == kAllTries
                            ? std::string("wszystkie hipotezy")
                            : std::to_string(extra_tries) + " kolejnych kluczy")
                    << ") ---\n";
      }
    }
  }
  choose_best_key(res, threshold);
  return res;
}

} // namespace affine
