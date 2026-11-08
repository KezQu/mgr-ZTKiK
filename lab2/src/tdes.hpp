// 3DES (TDEA): klucz w opcji 1 (168 bitów) oraz szyfr 3DES w trybie CBC.
#pragma once

#include "cipher.hpp"
#include "openssl_utils.hpp"

// Klucz TDEA w opcji 1 (NIST SP 800-67): trzy niezależne, parami różne
// klucze DES K1, K2, K3 (3 x 64 bity, z czego 3 x 56 bitów efektywnych).
class TripleDesKey {
public:
  static constexpr int kBits = 168;
  static constexpr std::size_t kSize = 24;

  static TripleDesKey generate();

  int bits() const { return kBits; }
  const Bytes &bytes() const { return bytes_; }

private:
  explicit TripleDesKey(Bytes bytes) : bytes_(std::move(bytes)) {}

  Bytes bytes_;
};

// 3DES-CBC z dopełnieniem PKCS#7, IV 64 bity.
class TripleDesCbc : public Cipher {
public:
  static constexpr std::size_t kBlockSize = 8;

  explicit TripleDesCbc(TripleDesKey key);

  std::string name() const override { return "3DES-168-CBC"; }
  std::string family() const override { return "3DES"; }
  std::string mode() const override { return "CBC/PKCS#7"; }
  int key_bits() const override { return key_.bits(); }
  std::size_t iv_size() const override { return kBlockSize; }
  // PKCS#7 zawsze dodaje od 1 do 8 bajtów dopełnienia.
  std::size_t buffer_size(std::size_t plaintext_size) const override {
    return plaintext_size + kBlockSize;
  }

  void encrypt(const Bytes &iv, const Bytes &plaintext, Buffer &out) override;
  void decrypt(const Bytes &iv, const Buffer &ciphertext, Buffer &out) override;

private:
  TripleDesKey key_;
  CipherPtr cipher_;
};
