// Zapis wyników do formatu JSON (wejście dla plots.py).
#pragma once

#include "cipher_benchmark.hpp"
#include "keygen_benchmark.hpp"
#include "options.hpp"

#include <string>
#include <vector>

std::string results_to_json(const Options &opt,
                            const std::vector<KeygenResult> &keygen,
                            const std::vector<CipherResult> &cipher);
