// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "crypto/rsa.hpp"

using namespace crypto;

namespace {
const uint8_t* p(const std::string& s) {
  return reinterpret_cast<const uint8_t*>(s.data());
}
}  // namespace

class RsaTest : public ::testing::Test {
 protected:
  void SetUp() override { ASSERT_TRUE(rsa_generate(&priv, &pub, 2048)); }
  std::string priv, pub;
};

TEST_F(RsaTest, GeneratesPemPair) {
  EXPECT_NE(priv.find("PRIVATE KEY"), std::string::npos);
  EXPECT_NE(pub.find("PUBLIC KEY"), std::string::npos);
}

TEST_F(RsaTest, SignVerifyRoundTrip) {
  const std::string msg = "firmware-v2.0.1-sha256";
  std::vector<uint8_t> sig;
  ASSERT_TRUE(rsa_sign(priv, p(msg), msg.size(), &sig));
  EXPECT_FALSE(sig.empty());
  EXPECT_TRUE(rsa_verify(pub, p(msg), msg.size(), sig.data(), sig.size()));
}

TEST_F(RsaTest, RejectsTamperedMessage) {
  const std::string msg = "original";
  std::vector<uint8_t> sig;
  ASSERT_TRUE(rsa_sign(priv, p(msg), msg.size(), &sig));
  const std::string tampered = "0riginal";
  EXPECT_FALSE(
      rsa_verify(pub, p(tampered), tampered.size(), sig.data(), sig.size()));
}

TEST_F(RsaTest, RejectsWrongKey) {
  std::string priv2, pub2;
  ASSERT_TRUE(rsa_generate(&priv2, &pub2, 2048));
  const std::string msg = "data";
  std::vector<uint8_t> sig;
  ASSERT_TRUE(rsa_sign(priv, p(msg), msg.size(), &sig));
  EXPECT_FALSE(rsa_verify(pub2, p(msg), msg.size(), sig.data(), sig.size()));
}
