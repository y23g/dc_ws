// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "crypto/sha256.hpp"

namespace fs = std::filesystem;
using namespace crypto;

namespace {
const uint8_t* p(const char* s) { return reinterpret_cast<const uint8_t*>(s); }
}  // namespace

TEST(Sha256, KnownVectors) {
  EXPECT_EQ(
      sha256_hex(p(""), 0),
      "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  EXPECT_EQ(
      sha256_hex(p("abc"), 3),
      "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}

TEST(Sha256, FileMatchesBuffer) {
  const auto path = (fs::temp_directory_path() /
                     ("sha_" + std::to_string(::getpid()) + ".bin"))
                        .string();
  {
    std::ofstream f(path, std::ios::binary);
    f << "abc";
  }
  EXPECT_EQ(sha256_file_hex(path), sha256_hex(p("abc"), 3));
  fs::remove(path);
}

TEST(Sha256, MissingFileEmpty) {
  EXPECT_TRUE(sha256_file_hex("/no/such/file").empty());
}
