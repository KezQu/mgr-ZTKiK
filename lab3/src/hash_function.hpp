#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using Bytes = std::vector<std::uint8_t>;

class HashFunction {
public:
  virtual ~HashFunction() = default;
  virtual std::string name() const = 0;
  virtual std::size_t digest_size() const = 0;
  virtual void hash(const std::uint8_t *in, std::size_t len,
                    std::uint8_t *out) = 0;

  Bytes hash(const Bytes &msg);
};

class EvpHash : public HashFunction {
public:
  EvpHash(const std::string &openssl_name, const std::string &display_name);
  ~EvpHash() override;
  EvpHash(const EvpHash &) = delete;
  EvpHash &operator=(const EvpHash &) = delete;

  std::string name() const override { return display_name_; }
  std::size_t digest_size() const override { return size_; }
  void hash(const std::uint8_t *in, std::size_t len,
            std::uint8_t *out) override;
  using HashFunction::hash;

private:
  std::string display_name_;
  struct evp_md_st *md_ = nullptr;
  struct evp_md_ctx_st *ctx_ = nullptr;
  std::size_t size_ = 0;
};

class AsconHash : public HashFunction {
public:
  std::string name() const override { return "Ascon-Hash256"; }
  std::size_t digest_size() const override { return 32; }
  void hash(const std::uint8_t *in, std::size_t len,
            std::uint8_t *out) override;
  using HashFunction::hash;
};

std::vector<std::unique_ptr<HashFunction>> make_hash_functions();
