#include "rsa.hpp"

#include <openssl/rsa.h>

#include <stdexcept>

RsaKeyPair RsaKeyPair::generate(int bits) {
  PkeyCtxPtr ctx(EVP_PKEY_CTX_new_from_name(nullptr, "RSA", nullptr));
  if (!ctx)
    ossl_fail("EVP_PKEY_CTX_new_from_name");
  check(EVP_PKEY_keygen_init(ctx.get()), "EVP_PKEY_keygen_init");
  check(EVP_PKEY_CTX_set_rsa_keygen_bits(ctx.get(), bits),
        "set_rsa_keygen_bits");
  EVP_PKEY *raw = nullptr;
  check(EVP_PKEY_generate(ctx.get(), &raw), "EVP_PKEY_generate");
  return RsaKeyPair(PkeyPtr(raw));
}

int RsaKeyPair::bits() const { return EVP_PKEY_get_bits(pkey_.get()); }

std::size_t RsaKeyPair::modulus_size() const {
  return static_cast<std::size_t>(EVP_PKEY_get_size(pkey_.get()));
}

namespace {

// Kontekst operacji z ustawionym dopełnieniem OAEP (SHA-256 + MGF1-SHA-256).
PkeyCtxPtr new_oaep_ctx(EVP_PKEY *key, bool encrypt) {
  PkeyCtxPtr ctx(EVP_PKEY_CTX_new_from_pkey(nullptr, key, nullptr));
  if (!ctx)
    ossl_fail("EVP_PKEY_CTX_new_from_pkey");
  if (encrypt)
    check(EVP_PKEY_encrypt_init(ctx.get()), "encrypt_init");
  else
    check(EVP_PKEY_decrypt_init(ctx.get()), "decrypt_init");
  check(EVP_PKEY_CTX_set_rsa_padding(ctx.get(), RSA_PKCS1_OAEP_PADDING),
        "set_rsa_padding");
  check(EVP_PKEY_CTX_set_rsa_oaep_md_name(ctx.get(), "SHA256", nullptr),
        "set_oaep_md");
  check(EVP_PKEY_CTX_set_rsa_mgf1_md_name(ctx.get(), "SHA256", nullptr),
        "set_mgf1_md");
  return ctx;
}

} // namespace

RsaOaep::RsaOaep(RsaKeyPair key) : key_(std::move(key)) {}

std::string RsaOaep::name() const {
  return "RSA-" + std::to_string(key_bits()) + "-OAEP";
}

void RsaOaep::encrypt(const Bytes & /*iv*/, const Bytes &plaintext,
                      Buffer &out) {
  if (plaintext.size() > max_plaintext_size())
    throw std::invalid_argument("RSA-OAEP: wiadomość za długa");
  PkeyCtxPtr ctx = new_oaep_ctx(key_.get(), true);
  out.size = out.data.size();
  check(EVP_PKEY_encrypt(ctx.get(), out.data.data(), &out.size,
                         plaintext.data(), plaintext.size()),
        "EVP_PKEY_encrypt");
}

void RsaOaep::decrypt(const Bytes & /*iv*/, const Buffer &ciphertext,
                      Buffer &out) {
  PkeyCtxPtr ctx = new_oaep_ctx(key_.get(), false);
  out.size = out.data.size();
  check(EVP_PKEY_decrypt(ctx.get(), out.data.data(), &out.size,
                         ciphertext.data.data(), ciphertext.size),
        "EVP_PKEY_decrypt");
}
