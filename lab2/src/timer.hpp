// Pomiar czasu wykonania fragmentu kodu.
#pragma once

#include <chrono>

using Clock = std::chrono::steady_clock;

inline double elapsed_ns(Clock::time_point since) {
  return std::chrono::duration<double, std::nano>(Clock::now() - since).count();
}

// Wykonuje f() i zwraca czas jego wykonania w nanosekundach.
template <typename F> double time_ns(F &&f) {
  auto t0 = Clock::now();
  f();
  return elapsed_ns(t0);
}
