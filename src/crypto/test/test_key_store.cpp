// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include <filesystem>
#include <string>

#include "crypto/hex.hpp"
#include "crypto/key_store.hpp"

namespace fs = std::filesystem;
using namespace crypto;

TEST(Hex, RoundTrip) {
  const std::vector<uint8_t> in = {0x00, 0x0f, 0xa5, 0xff};
  const std::string h = to_hex(in);
  EXPECT_EQ(h, "000fa5ff");
  std::vector<uint8_t> out;
  ASSERT_TRUE(from_hex(h, &out));
  EXPECT_EQ(out, in);
}

TEST(Hex, RejectsBadInput) {
  std::vector<uint8_t> out;
  EXPECT_FALSE(from_hex("abc", &out));   // 奇数长度
  EXPECT_FALSE(from_hex("zz", &out));    // 非法字符
}

TEST(KeyStore, GenerateAndGet) {
  KeyStore ks;
  const std::string id = ks.generate_key();
  EXPECT_EQ(id.size(), 24u);  // 12 字节 hex
  EXPECT_TRUE(ks.has(id));
  ASSERT_TRUE(ks.get(id).has_value());
  EXPECT_FALSE(ks.get("nonexistent").has_value());
}

TEST(KeyStore, PersistAndReload) {
  const auto path = (fs::temp_directory_path() /
                     ("keystore_" + std::to_string(::getpid()) + ".txt"))
                        .string();
  KeyStore ks;
  const std::string id = ks.generate_key();
  const Key original = ks.get(id).value();
  ASSERT_TRUE(ks.save(path));

  KeyStore loaded;
  ASSERT_TRUE(loaded.load(path));
  EXPECT_EQ(loaded.size(), 1u);
  ASSERT_TRUE(loaded.get(id).has_value());
  EXPECT_EQ(loaded.get(id).value(), original);

  fs::remove(path);
}
