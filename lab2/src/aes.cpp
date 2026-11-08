#include "aes.hpp"

#include <stdexcept>

AesKey AesKey::generate(int bits) {
  if (bits != 128 && bits != 192 && bits != 256)
    throw std::invalid_argument("AES: niepoprawna długość klucza");
  return AesKey(random_bytes(static_cast<std::size_t>(bits) / 8));
}

AesGcm::AesGcm(AesKey key)
    : key_(std::move(key)),
      cipher_(fetch_cipher(key_.bits() == 128   ? "AES-128-GCM"
                           : key_.bits() == 192 ? "AES-192-GCM"
                                                : "AES-256-GCM")) {}

std::string AesGcm::name() const {
  return "AES-" + std::to_string(key_bits()) + "-GCM";
}

void AesGcm::encrypt(const Bytes &iv, const Bytes &plaintext, Buffer &out) {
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
  check(EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_GET_TAG, kTagSize,
                            out.data.data() + out.size),
        "GET_TAG");
  out.size += kTagSize;
}

void AesGcm::decrypt(const Bytes &iv, const Buffer &ciphertext, Buffer &out) {
  if (ciphertext.size < kTagSize)
    throw std::runtime_error("AES-GCM: szyfrogram krótszy niż znacznik");
  std::size_t data_len = ciphertext.size - kTagSize;
  // EVP_CTRL_GCM_SET_TAG wymaga wskaźnika niebędącego const.
  auto *tag = const_cast<unsigned char *>(ciphertext.data.data() + data_len);

  int len = 0;
  CipherCtxPtr ctx = new_cipher_ctx();
  check(EVP_DecryptInit_ex2(ctx.get(), cipher_.get(), key_.bytes().data(),
                            iv.data(), nullptr),
        "DecryptInit");
  check(EVP_DecryptUpdate(ctx.get(), out.data.data(), &len,
                          ciphertext.data.data(), static_cast<int>(data_len)),
        "DecryptUpdate");
  out.size = static_cast<std::size_t>(len);
  check(EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_SET_TAG, kTagSize, tag),
        "SET_TAG");
  check(EVP_DecryptFinal_ex(ctx.get(), out.data.data() + out.size, &len),
        "DecryptFinal (tag)");
  out.size += static_cast<std::size_t>(len);
}
