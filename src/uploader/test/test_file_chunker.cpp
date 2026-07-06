// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "crypto/sha256.hpp"
#include "uploader/file_chunker.hpp"

namespace fs = std::filesystem;
using namespace uploader;

namespace {
std::string write_temp(const std::string& tag, size_t bytes, char fill = 'A') {
  const auto path = (fs::temp_directory_path() /
                     ("chunk_" + tag + "_" + std::to_string(::getpid()) + ".bin"))
                        .string();
  std::ofstream f(path, std::ios::binary);
  std::vector<char> data(bytes, fill);
  f.write(data.data(), static_cast<std::streamsize>(bytes));
  return path;
}
}  // namespace

TEST(FileChunker, ChunkCountRoundsUp) {
  const auto path = write_temp("count", 3500);
  FileChunker c(path, 1024);
  ASSERT_TRUE(c.open());
  EXPECT_EQ(c.file_size(), 3500u);
  EXPECT_EQ(c.total_chunks(), 4u);  // 1024*3 + 428
  fs::remove(path);
}

TEST(FileChunker, LastChunkPartial) {
  const auto path = write_temp("partial", 3500);
  FileChunker c(path, 1024);
  ASSERT_TRUE(c.open());
  std::vector<uint8_t> buf;
  ASSERT_TRUE(c.read_chunk(0, &buf));
  EXPECT_EQ(buf.size(), 1024u);
  ASSERT_TRUE(c.read_chunk(3, &buf));
  EXPECT_EQ(buf.size(), 428u);  // 3500 - 3072
  EXPECT_FALSE(c.read_chunk(4, &buf));  // 越界
  fs::remove(path);
}

TEST(FileChunker, EmptyFileZeroChunks) {
  const auto path = write_temp("empty", 0);
  FileChunker c(path, 1024);
  ASSERT_TRUE(c.open());
  EXPECT_EQ(c.total_chunks(), 0u);
  fs::remove(path);
}

TEST(FileChunker, MissingFileOpenFails) {
  FileChunker c("/no/such/file.bin", 1024);
  EXPECT_FALSE(c.open());
}

TEST(FileChunker, FileSha256Matches) {
  const auto path = write_temp("sha", 2048, 'Z');
  FileChunker c(path, 1024);
  ASSERT_TRUE(c.open());
  std::vector<char> all(2048, 'Z');
  EXPECT_EQ(c.file_sha256_hex(),
            crypto::sha256_hex(reinterpret_cast<const uint8_t*>(all.data()), all.size()));
  fs::remove(path);
}
