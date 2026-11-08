// Wspólne narzędzia do pracy z OpenSSL: obsługa błędów, losowe bajty,
// inteligentne wskaźniki (RAII) na obiekty biblioteki.
#pragma once

#include <openssl/evp.h>

#include <cstddef>
#include <memory>
#include <vector>

using Bytes = std::vector<unsigned char>;

// Bufor wyjściowy alokowany przed pomiarem czasu, aby alokacja pamięci nie
// wliczała się do czasu szyfrowania. `data.size()` to pojemność bufora,
// a `size` to liczba faktycznie zapisanych bajtów.
struct Buffer {
  Bytes data;
  std::size_t size = 0;

  explicit Buffer(std::size_t capacity) : data(capacity) {}
};

// Rzuca std::runtime_error z opisem błędów z kolejki OpenSSL.
[[noreturn]] void ossl_fail(const char *what);

// Funkcje OpenSSL zwracają wartość <= 0 w przypadku błędu.
void check(int ok, const char *what);

// n bajtów z kryptograficznego generatora (DRBG) OpenSSL.
Bytes random_bytes(std::size_t n);

struct PkeyDeleter {
  void operator()(EVP_PKEY *p) const { EVP_PKEY_free(p); }
};
struct PkeyCtxDeleter {
  void operator()(EVP_PKEY_CTX *p) const { EVP_PKEY_CTX_free(p); }
};
struct CipherCtxDeleter {
  void operator()(EVP_CIPHER_CTX *p) const { EVP_CIPHER_CTX_free(p); }
};
struct CipherDeleter {
  void operator()(EVP_CIPHER *p) const { EVP_CIPHER_free(p); }
};

using PkeyPtr = std::unique_ptr<EVP_PKEY, PkeyDeleter>;
using PkeyCtxPtr = std::unique_ptr<EVP_PKEY_CTX, PkeyCtxDeleter>;
using CipherCtxPtr = std::unique_ptr<EVP_CIPHER_CTX, CipherCtxDeleter>;
using CipherPtr = std::unique_ptr<EVP_CIPHER, CipherDeleter>;

CipherCtxPtr new_cipher_ctx();

// Jednorazowe pobranie implementacji szyfru z providera (np. "AES-128-GCM"),
// dzięki czemu wyszukiwanie nie jest powtarzane przy każdej operacji.
CipherPtr fetch_cipher(const char *name);
