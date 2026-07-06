// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "crypto/sha256.hpp"

#include <openssl/evp.h>

#include <array>
#include <fstream>
#include <memory>
#include <vector>

#include "crypto/hex.hpp"

namespace crypto {

std::array<uint8_t, 32> sha256(const uint8_t* data, size_t n) {
  std::array<uint8_t, 32> out{};
  unsigned int len = 0;
  EVP_Digest(data, n, out.data(), &len, EVP_sha256(), nullptr);
  return out;
}

std::string sha256_hex(const uint8_t* data, size_t n) {
  const auto d = sha256(data, n);
  return to_hex(d.data(), d.size());
}

std::string sha256_file_hex(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return "";

  std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> ctx(
      EVP_MD_CTX_new(), EVP_MD_CTX_free);
  if (!ctx) return "";
  if (EVP_DigestInit_ex(ctx.get(), EVP_sha256(), nullptr) != 1) return "";

  std::vector<char> buf(64 * 1024);
  while (f) {
    f.read(buf.data(), static_cast<std::streamsize>(buf.size()));
    const std::streamsize got = f.gcount();
    if (got > 0) {
      EVP_DigestUpdate(ctx.get(), buf.data(), static_cast<size_t>(got));
    }
  }

  std::array<uint8_t, 32> out{};
  unsigned int len = 0;
  EVP_DigestFinal_ex(ctx.get(), out.data(), &len);
  return to_hex(out.data(), out.size());
}

}  // namespace crypto
