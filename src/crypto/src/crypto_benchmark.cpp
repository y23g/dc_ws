// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// AES-256-GCM 吞吐基准 (S07; 目标 >200MB/s @AES-NI)。
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "crypto/aes_gcm.hpp"

int main(int argc, char** argv) {
  const size_t mb = (argc > 1) ? std::strtoul(argv[1], nullptr, 10) : 256;
  const size_t bytes = mb * 1024 * 1024;

  std::vector<uint8_t> data(bytes, 0x5A);
  crypto::AesGcmCipher cipher(crypto::AesGcmCipher::random_key());

  const auto t0 = std::chrono::steady_clock::now();
  const auto blob = cipher.encrypt(data.data(), data.size());
  const auto t1 = std::chrono::steady_clock::now();

  std::vector<uint8_t> out;
  const bool ok = cipher.decrypt(blob, &out);
  const auto t2 = std::chrono::steady_clock::now();

  const double enc_s = std::chrono::duration<double>(t1 - t0).count();
  const double dec_s = std::chrono::duration<double>(t2 - t1).count();
  std::printf("AES-256-GCM  数据=%zuMB  加密=%.0fMB/s  解密=%.0fMB/s  验证=%s\n",
              mb, mb / enc_s, mb / dec_s, ok ? "OK" : "FAIL");
  return ok ? 0 : 1;
}
