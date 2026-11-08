#include "openssl_utils.hpp"

#include <openssl/err.h>
#include <openssl/rand.h>

#include <sstream>
#include <stdexcept>

void ossl_fail(const char *what) {
  std::ostringstream os;
  os << what << ": ";
  unsigned long e;
  while ((e = ERR_get_error()) != 0) {
    char buf[256];
    ERR_error_string_n(e, buf, sizeof(buf));
    os << buf << "; ";
  }
  throw std::runtime_error(os.str());
}

void check(int ok, const char *what) {
  if (ok <= 0)
    ossl_fail(what);
}

Bytes random_bytes(std::size_t n) {
  Bytes b(n);
  if (n)
    check(RAND_bytes(b.data(), static_cast<int>(n)), "RAND_bytes");
  return b;
}

CipherCtxPtr new_cipher_ctx() {
  CipherCtxPtr ctx(EVP_CIPHER_CTX_new());
  if (!ctx)
    ossl_fail("EVP_CIPHER_CTX_new");
  return ctx;
}

CipherPtr fetch_cipher(const char *name) {
  CipherPtr cipher(EVP_CIPHER_fetch(nullptr, name, nullptr));
  if (!cipher)
    ossl_fail("EVP_CIPHER_fetch");
  return cipher;
}
