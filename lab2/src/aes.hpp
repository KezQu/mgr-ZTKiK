// AES: klucz (128/192/256 bitów) oraz szyfr AES w trybie GCM.
#pragma once

#include "cipher.hpp"
#include "openssl_utils.hpp"

// Klucz AES to po prostu losowe bajty z zatwierdzonego generatora (DRBG),
// zgodnie z NIST SP 800-133 Rev. 2.
class AesKey {
public:
  static AesKey generate(int bits);

  int bits() const { return static_cast<int>(bytes_.size() * 8); }
  const Bytes &bytes() const { return bytes_; }

private:
  explicit AesKey(Bytes bytes) : bytes_(std::move(bytes)) {}

  Bytes bytes_;
};

// AES-GCM: IV 96 bitów, 128-bitowy znacznik uwierzytelniający dołączany
// na końcu szyfrogramu (szyfrogram || tag).
class AesGcm : public Cipher {
public:
  static constexpr std::size_t kIvSize = 12;
  static constexpr std::size_t kTagSize = 16;

  explicit AesGcm(AesKey key);

  std::string name() const override;
  std::string family() const override { return "AES"; }
  std::string mode() const override { return "GCM"; }
  int key_bits() const override { return key_.bits(); }
  std::size_t iv_size() const override { return kIvSize; }
  std::size_t buffer_size(std::size_t plaintext_size) const override {
    return plaintext_size + kTagSize;
  }

  void encrypt(const Bytes &iv, const Bytes &plaintext, Buffer &out) override;
  void decrypt(const Bytes &iv, const Buffer &ciphertext, Buffer &out) override;

private:
  AesKey key_;
  CipherPtr cipher_;
};
