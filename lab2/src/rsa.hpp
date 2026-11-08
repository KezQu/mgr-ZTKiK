// RSA: para kluczy (2048/3072/4096 bitów) oraz szyfr RSA-OAEP z SHA-256.
#pragma once

#include "cipher.hpp"
#include "openssl_utils.hpp"

// Para kluczy RSA (klucz publiczny i prywatny w jednym obiekcie EVP_PKEY),
// wykładnik publiczny e = 65537 (domyślny w OpenSSL).
class RsaKeyPair {
public:
  static RsaKeyPair generate(int bits);

  int bits() const;
  // Długość modułu w bajtach (k), równa długości szyfrogramu.
  std::size_t modulus_size() const;
  EVP_PKEY *get() const { return pkey_.get(); }

private:
  explicit RsaKeyPair(PkeyPtr pkey) : pkey_(std::move(pkey)) {}

  PkeyPtr pkey_;
};

// RSA-OAEP z SHA-256 jako funkcją skrótu i w MGF1. Szyfrowanie używa klucza
// publicznego, deszyfrowanie prywatnego. Szyfr nie korzysta z IV.
class RsaOaep : public Cipher {
public:
  static constexpr std::size_t kHashSize = 32; // SHA-256

  explicit RsaOaep(RsaKeyPair key);

  std::string name() const override;
  std::string family() const override { return "RSA"; }
  std::string mode() const override { return "OAEP/SHA-256"; }
  int key_bits() const override { return key_.bits(); }
  // OAEP: maks. długość wiadomości = k - 2 * hLen - 2.
  std::size_t max_plaintext_size() const override {
    return key_.modulus_size() - 2 * kHashSize - 2;
  }
  std::size_t buffer_size(std::size_t) const override {
    return key_.modulus_size();
  }

  void encrypt(const Bytes &iv, const Bytes &plaintext, Buffer &out) override;
  void decrypt(const Bytes &iv, const Buffer &ciphertext, Buffer &out) override;

private:
  RsaKeyPair key_;
};
