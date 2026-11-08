#ifndef AFFINE_HPP
#define AFFINE_HPP

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace affine {

inline constexpr std::string_view kAlphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

inline constexpr double kLettersFreq[26] = {
    .082, .015, .028, .043, .127, .022, .020, .061, .070,
    .002, .008, .040, .024, .067, .075, .019, .001, .060,
    .063, .091, .028, .010, .023, .001, .020, .001};

struct Ineffective {
  int a, b;
  std::string reason;
};

using LetterCounts = std::array<int, 26>;

struct Hypothesis {
  int x1, y1, x2, y2;
};

struct Candidate {
  int a, b;
  double score;
  std::string plaintext;
};

struct Result {
  std::optional<std::pair<int, int>> key;
  std::string plaintext;
  std::vector<Ineffective> ineffective;
  std::vector<Candidate> candidates;
};

enum class KeyStatus { Inadmissible, Duplicate, Rejected, Accepted };

inline constexpr int kAllTries = -1;

int mod26(int x);

std::string clean(const std::string &text);

int inverse(int a, int m = 26);

std::string encrypt(const std::string &text, int a, int b);

std::string decrypt(const std::string &ciphertext, int a, int b);

double english_score(const std::string &text);

std::vector<std::pair<int, int>> solve_system(int x1, int y1, int x2, int y2);

LetterCounts count_letters(const std::string &ciphertext);
void print_histogram(const LetterCounts &counts);

std::vector<int> most_frequent_cipher_letters(const LetterCounts &counts,
                                              std::size_t n = 6);
std::vector<int> most_frequent_english_letters(std::size_t n = 6);
void print_top_letters(const std::vector<int> &cipher_top,
                       const std::vector<int> &plain_top);

std::vector<Hypothesis> generate_hypotheses(const std::vector<int> &plain_top,
                                            const std::vector<int> &cipher_top);
std::string describe(const Hypothesis &h);

KeyStatus test_key(const std::string &ciphertext, const std::string &label,
                   int a, int b, double threshold, Result &res);

void choose_best_key(Result &res, double threshold);

Result cryptanalysis(const std::string &ciphertext, double threshold = 0.055,
                     int extra_tries = 0);

} // namespace affine

#endif
