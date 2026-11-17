#include "hash_function.hpp"

#include <openssl/err.h>
#include <openssl/evp.h>

#include <cstring>
#include <stdexcept>

extern "C" {
#include "crypto_hash.h"
}

namespace {

[[noreturn]] void ossl_fail(const std::string &what) {
  char buf[256];
  ERR_error_string_n(ERR_get_error(), buf, sizeof(buf));
  throw std::runtime_error(what + ": " + buf);
}

// SHA-256 i SHA3-256 z OpenSSL 3 (EVP API). Implementacja algorytmu jest
// pobierana z providera raz, a kontekst jest używany ponownie, więc w pomiarze
// czasu nie ma narzutu wyszukiwania algorytmu ani alokacji kontekstu.
class OpensslHash : public HashFunction {
public:
  OpensslHash(std::string display_name, const char *ossl_name)
      : name_(std::move(display_name)),
        md_(EVP_MD_fetch(nullptr, ossl_name, nullptr)), ctx_(EVP_MD_CTX_new()) {
    if (!md_ || !ctx_)
      ossl_fail(std::string("EVP_MD_fetch ") + ossl_name);
    if (EVP_MD_get_size(md_.get()) != static_cast<int>(DIGEST_BYTES))
      throw std::runtime_error(name_ + ": nieoczekiwana długość skrótu");
  }

  std::string name() const override { return name_; }
  std::string implementation() const override {
    return std::string("OpenSSL EVP (") + EVP_MD_get0_name(md_.get()) + ")";
  }

  void hash(const std::uint8_t *in, std::size_t len,
            std::uint8_t *out) override {
    unsigned int out_len = 0;
    if (EVP_DigestInit_ex2(ctx_.get(), md_.get(), nullptr) <= 0 ||
        EVP_DigestUpdate(ctx_.get(), in, len) <= 0 ||
        EVP_DigestFinal_ex(ctx_.get(), out, &out_len) <= 0)
      ossl_fail(name_);
  }
  using HashFunction::hash;

private:
  struct MdDeleter {
    void operator()(EVP_MD *p) const { EVP_MD_free(p); }
  };
  struct CtxDeleter {
    void operator()(EVP_MD_CTX *p) const { EVP_MD_CTX_free(p); }
  };

  std::string name_;
  std::unique_ptr<EVP_MD, MdDeleter> md_;
  std::unique_ptr<EVP_MD_CTX, CtxDeleter> ctx_;
};

// Ascon-Hash256 (NIST SP 800-232) - referencyjna implementacja autorów
// algorytmu (github.com/ascon/ascon-c, wariant opt64), patrz third_party/.
class AsconHash256 : public HashFunction {
public:
  std::string name() const override { return "Ascon-Hash256"; }
  std::string implementation() const override {
    return "ascon-c (crypto_hash/asconhash256/opt64)";
  }

  void hash(const std::uint8_t *in, std::size_t len,
            std::uint8_t *out) override {
    crypto_hash(out, in, len);
  }
  using HashFunction::hash;
};

// Funkcja kontrolna: XOR kolejnych 32-bajtowych bloków wiadomości.
// Jest liniowa, więc zmiana jednego bitu wejścia zmienia dokładnie jeden bit
// wyjścia - pokazuje, jak wyglądają wyniki testów dla złej funkcji skrótu.
class XorFoldHash : public HashFunction {
public:
  std::string name() const override { return "XOR-fold"; }
  std::string implementation() const override {
    return "własna (kontrolna, niekryptograficzna)";
  }
  bool is_cryptographic() const override { return false; }

  void hash(const std::uint8_t *in, std::size_t len,
            std::uint8_t *out) override {
    std::memset(out, 0, DIGEST_BYTES);
    for (std::size_t i = 0; i < len; ++i)
      out[i % DIGEST_BYTES] ^= in[i];
  }
  using HashFunction::hash;
};

Digest from_hex(const char *hex) {
  Digest d{};
  for (std::size_t i = 0; i < DIGEST_BYTES; ++i)
    d[i] = static_cast<std::uint8_t>(std::stoul(std::string(hex + 2 * i, 2),
                                                nullptr, 16));
  return d;
}

} // namespace

std::vector<HashPtr> make_hash_functions(bool with_control) {
  std::vector<HashPtr> v;
  v.push_back(std::make_unique<OpensslHash>("SHA-256", "SHA2-256"));
  v.push_back(std::make_unique<OpensslHash>("SHA3-256", "SHA3-256"));
  v.push_back(std::make_unique<AsconHash256>());
  if (with_control)
    v.push_back(std::make_unique<XorFoldHash>());
  return v;
}

void self_test(const std::vector<HashPtr> &hashes) {
  struct Vector {
    const char *name;
    Bytes msg;
    const char *digest;
  };
  const Bytes abc = {'a', 'b', 'c'};
  const Vector vectors[] = {
      {"SHA-256", abc,
       "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"},
      {"SHA-256", {},
       "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
      {"SHA3-256", abc,
       "3a985da74fe225b2045c172d6bd390bd855f086e3e9d525b46bfe24511431532"},
      {"SHA3-256", {},
       "a7ffc6f8bf1ed76651c14756a061d662f580ff4de43b49fa82d80a4b80f8434a"},
      // Wektory KAT z LWC_HASH_KAT_128_256.txt (Count = 1 i 3).
      {"Ascon-Hash256", {},
       "0b3be5850f2f6b98caf29f8fdea89b64a1fa70aa249b8f839bd53baa304d92b2"},
      {"Ascon-Hash256", {0x00, 0x01},
       "6115e7c9c4081c2797fc8fe1bc57a836afa1c5381e556dd583860ca2dfb48dd2"},
  };
  for (const auto &h : hashes)
    for (const auto &v : vectors)
      if (h->name() == v.name && h->hash(v.msg) != from_hex(v.digest))
        throw std::runtime_error("self-test nie powiódł się dla " + h->name());
}
