// Zestawy danych wejściowych do testów statystycznych. Wiadomości mają stałą
// długość i są przechowywane w jednym ciągłym buforze.
#pragma once

#include "hash_function.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

class Dataset {
public:
  Dataset(std::string id, std::string description, std::size_t msg_len)
      : id_(std::move(id)), description_(std::move(description)),
        msg_len_(msg_len) {}

  const std::string &id() const { return id_; }
  const std::string &description() const { return description_; }
  std::size_t msg_len() const { return msg_len_; }
  std::size_t msg_bits() const { return msg_len_ * 8; }
  std::size_t size() const { return data_.size() / msg_len_; }

  const std::uint8_t *msg(std::size_t i) const {
    return data_.data() + i * msg_len_;
  }
  // Dodaje wiadomość wypełnioną zerami i zwraca wskaźnik do niej.
  std::uint8_t *append() {
    data_.resize(data_.size() + msg_len_, 0);
    return data_.data() + data_.size() - msg_len_;
  }
  void reserve(std::size_t n) { data_.reserve(n * msg_len_); }

private:
  std::string id_, description_;
  std::size_t msg_len_;
  Bytes data_;
};

// n wiadomości z generatora mt19937_64 (stałe ziarno - powtarzalność).
Dataset make_random_dataset(std::size_t n, std::size_t len, std::uint64_t seed);

// Kolejne liczby 0, 1, ..., n-1 zapisane big-endian na końcu wiadomości
// wypełnionej zerami - dane silnie ustrukturyzowane, o niskiej entropii.
Dataset make_counter_dataset(std::size_t n, std::size_t len);

// Wszystkie wiadomości o wadze Hamminga 0, 1 lub 2 (same zera z co najwyżej
// dwoma ustawionymi bitami): 1 + L + L(L-1)/2 wiadomości, L = 8 * len.
Dataset make_low_weight_dataset(std::size_t len);

// Bit o indeksie i (0 = najstarszy bit pierwszego bajtu).
inline unsigned get_bit(const std::uint8_t *p, std::size_t i) {
  return (p[i >> 3] >> (7 - (i & 7))) & 1u;
}
inline void flip_bit(std::uint8_t *p, std::size_t i) {
  p[i >> 3] ^= static_cast<std::uint8_t>(0x80u >> (i & 7));
}
