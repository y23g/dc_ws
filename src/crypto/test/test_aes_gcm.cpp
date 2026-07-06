// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include <chrono>
#include <string>
#include <vector>

#include "crypto/aes_gcm.hpp"
#include "crypto/hex.hpp"

using namespace crypto;

namespace {
std::vector<uint8_t> bytes_of(const std::string& s) {
  return std::vector<uint8_t>(s.begin(), s.end());
}
}  // namespace

TEST(AesGcm, RoundTrip) {
  AesGcmCipher c(AesGcmCipher::random_key());
  const auto pt = bytes_of("Zing1 Kit 机密数据帧");
  const auto blob = c.encrypt(pt.data(), pt.size());

  std::vector<uint8_t> out;
  ASSERT_TRUE(c.decrypt(blob, &out));
  EXPECT_EQ(out, pt);
  EXPECT_NE(blob.ciphertext, pt);  // 确实被加密
}

TEST(AesGcm, EmptyPlaintext) {
  AesGcmCipher c(AesGcmCipher::random_key());
  const auto blob = c.encrypt(nullptr, 0);
  std::vector<uint8_t> out;
  EXPECT_TRUE(c.decrypt(blob, &out));
  EXPECT_TRUE(out.empty());
}

TEST(AesGcm, TamperedCiphertextFails) {
  AesGcmCipher c(AesGcmCipher::random_key());
  const auto pt = bytes_of("important");
  auto blob = c.encrypt(pt.data(), pt.size());
  blob.ciphertext[0] ^= 0xFF;  // 篡改

  std::vector<uint8_t> out;
  EXPECT_FALSE(c.decrypt(blob, &out));
}

TEST(AesGcm, TamperedTagFails) {
  AesGcmCipher c(AesGcmCipher::random_key());
  const auto pt = bytes_of("important");
  auto blob = c.encrypt(pt.data(), pt.size());
  blob.tag[0] ^= 0xFF;

  std::vector<uint8_t> out;
  EXPECT_FALSE(c.decrypt(blob, &out));
}

TEST(AesGcm, WrongKeyFails) {
  AesGcmCipher enc(AesGcmCipher::random_key());
  AesGcmCipher dec(AesGcmCipher::random_key());
  const auto pt = bytes_of("secret");
  const auto blob = enc.encrypt(pt.data(), pt.size());

  std::vector<uint8_t> out;
  EXPECT_FALSE(dec.decrypt(blob, &out));
}

TEST(AesGcm, AadMustMatch) {
  AesGcmCipher c(AesGcmCipher::random_key());
  const auto pt = bytes_of("payload");
  const auto aad1 = bytes_of("session=001");
  const auto aad2 = bytes_of("session=002");
  const auto blob = c.encrypt(pt.data(), pt.size(), aad1.data(), aad1.size());

  std::vector<uint8_t> out;
  EXPECT_TRUE(c.decrypt(blob, &out, aad1.data(), aad1.size()));
  EXPECT_FALSE(c.decrypt(blob, &out, aad2.data(), aad2.size()));
}

TEST(AesGcm, ThroughputAboveFloor) {
  // 功能性性能护栏 (CI 保守阈值 50MB/s; 真机 AES-NI 目标 >200MB/s)。
  const size_t bytes = 16 * 1024 * 1024;
  std::vector<uint8_t> data(bytes, 0x33);
  AesGcmCipher c(AesGcmCipher::random_key());

  const auto t0 = std::chrono::steady_clock::now();
  const auto blob = c.encrypt(data.data(), data.size());
  const double s = std::chrono::duration<double>(
                       std::chrono::steady_clock::now() - t0).count();
  const double mbps = (bytes / (1024.0 * 1024.0)) / s;
  EXPECT_GT(mbps, 50.0) << "实测 " << mbps << " MB/s";
}
