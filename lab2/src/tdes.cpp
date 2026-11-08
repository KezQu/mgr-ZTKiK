#include "tdes.hpp"

#include <cstring>

namespace {

// W DES najmłodszy bit każdego bajtu klucza jest bitem nieparzystości.
void set_odd_parity(Bytes &key) {
  for (unsigned char &byte : key) {
    unsigned char b = byte & 0xFE;
    b |= static_cast<unsigned char>((__builtin_popcount(b) & 1) == 0);
    byte = b;
  }
}

bool same_subkey(const Bytes &k, std::size_t i, std::size_t j) {
  return std::memcmp(k.data() + 8 * i, k.data() + 8 * j, 8) == 0;
}

} // namespace

TripleDesKey TripleDesKey::generate() {
  Bytes k;
  do {
    k = random_bytes(kSize);
    set_odd_parity(k);
  } while (same_subkey(k, 0, 1) || same_subkey(k, 1, 2) ||
           same_subkey(k, 0, 2));
  return TripleDesKey(std::move(k));
}

TripleDesCbc::TripleDesCbc(TripleDesKey key)
    : key_(std::move(key)), cipher_(fetch_cipher("DES-EDE3-CBC")) {}

// Dopełnienie PKCS#7 jest domyślnie włączone w EVP dla trybu CBC.
void TripleDesCbc::encrypt(const Bytes &iv, const Bytes &plaintext,
                           Buffer &out) {
  int len = 0;
  CipherCtxPtr ctx = new_cipher_ctx();
  check(EVP_EncryptInit_ex2(ctx.get(), cipher_.get(), key_.bytes().data(),
                            iv.data(), nullptr),
        "EncryptInit");
  check(EVP_EncryptUpdate(ctx.get(), out.data.data(), &len, plaintext.data(),
                          static_cast<int>(plaintext.size())),
        "EncryptUpdate");
  out.size = static_cast<std::size_t>(len);
  check(EVP_EncryptFinal_ex(ctx.get(), out.data.data() + out.size, &len),
        "EncryptFinal");
  out.size += static_cast<std::size_t>(len);
}

void TripleDesCbc::decrypt(const Bytes &iv, const Buffer &ciphertext,
                           Buffer &out) {
  int len = 0;
  CipherCtxPtr ctx = new_cipher_ctx();
  check(EVP_DecryptInit_ex2(ctx.get(), cipher_.get(), key_.bytes().data(),
                            iv.data(), nullptr),
        "DecryptInit");
  check(EVP_DecryptUpdate(ctx.get(), out.data.data(), &len,
                          ciphertext.data.data(),
                          static_cast<int>(ciphertext.size)),
        "DecryptUpdate");
  out.size = static_cast<std::size_t>(len);
  check(EVP_DecryptFinal_ex(ctx.get(), out.data.data() + out.size, &len),
        "DecryptFinal (padding)");
  out.size += static_cast<std::size_t>(len);
}
