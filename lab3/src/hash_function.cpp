#include "hash_function.hpp"

#include <openssl/evp.h>

#include <stdexcept>

extern "C" int crypto_hash(unsigned char *out, const unsigned char *in,
                           unsigned long long inlen);

Bytes HashFunction::hash(const Bytes &msg) {
  Bytes out(digest_size());
  hash(msg.data(), msg.size(), out.data());
  return out;
}

EvpHash::EvpHash(const std::string &openssl_name,
                 const std::string &display_name)
    : display_name_(display_name) {
  md_ = EVP_MD_fetch(nullptr, openssl_name.c_str(), nullptr);
  ctx_ = EVP_MD_CTX_new();
  if (!md_ || !ctx_) {
    throw std::runtime_error("OpenSSL: brak algorytmu " + openssl_name);
  }
  size_ = static_cast<std::size_t>(EVP_MD_get_size(md_));
}

EvpHash::~EvpHash() {
  EVP_MD_CTX_free(ctx_);
  EVP_MD_free(md_);
}

void EvpHash::hash(const std::uint8_t *in, std::size_t len, std::uint8_t *out) {
  unsigned int out_len = 0;
  if (EVP_DigestInit_ex2(ctx_, md_, nullptr) != 1 ||
      EVP_DigestUpdate(ctx_, in, len) != 1 ||
      EVP_DigestFinal_ex(ctx_, out, &out_len) != 1) {
    throw std::runtime_error("OpenSSL: błąd liczenia skrótu " + display_name_);
  }
}

void AsconHash::hash(const std::uint8_t *in, std::size_t len,
                     std::uint8_t *out) {
  crypto_hash(out, in, len);
}

std::vector<std::unique_ptr<HashFunction>> make_hash_functions() {
  std::vector<std::unique_ptr<HashFunction>> v;
  v.push_back(std::make_unique<EvpHash>("SHA2-256", "SHA-256"));
  v.push_back(std::make_unique<EvpHash>("SHA3-256", "SHA3-256"));
  v.push_back(std::make_unique<AsconHash>());
  return v;
}
