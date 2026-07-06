// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "uploader/session_uploader.hpp"
#include "fake_upload_transport.hpp"

namespace fs = std::filesystem;
using namespace uploader;
using edge_agent_core::Session;

namespace {
std::string write_temp(const std::string& tag, size_t bytes) {
  const auto path = (fs::temp_directory_path() /
                     ("up_" + tag + "_" + std::to_string(::getpid()) + ".bin"))
                        .string();
  std::ofstream f(path, std::ios::binary);
  std::vector<char> data(bytes, 'A');
  f.write(data.data(), static_cast<std::streamsize>(bytes));
  return path;
}
Session make_session() {
  Session s;
  s.session_id = "sess_test_001";
  return s;
}
}  // namespace

TEST(SessionUploader, FullUpload) {
  const auto path = write_temp("full", 3500);  // 4 片 @1KB
  auto t = std::make_shared<FakeUploadTransport>();
  SessionUploader up(t);

  const auto stats = up.upload(make_session(), path, 1024);
  EXPECT_TRUE(stats.ok);
  EXPECT_EQ(stats.total_chunks, 4u);
  EXPECT_EQ(stats.uploaded, 4u);
  EXPECT_EQ(stats.skipped, 0u);
  EXPECT_EQ(t->uploaded.size(), 4u);
  EXPECT_FALSE(stats.file_sha256.empty());
  EXPECT_EQ(t->completed_sha, stats.file_sha256);
  fs::remove(path);
}

TEST(SessionUploader, ResumeSkipsReceived) {
  const auto path = write_temp("resume", 4096);  // 4 片 @1KB
  auto t = std::make_shared<FakeUploadTransport>();
  t->preset_received = {0, 2};  // 已收 0 和 2
  SessionUploader up(t);

  const auto stats = up.upload(make_session(), path, 1024);
  EXPECT_TRUE(stats.ok);
  EXPECT_EQ(stats.skipped, 2u);
  EXPECT_EQ(stats.uploaded, 2u);
  // 仅上传缺失的 1 和 3。
  EXPECT_EQ(t->uploaded.count(1), 1u);
  EXPECT_EQ(t->uploaded.count(3), 1u);
  EXPECT_EQ(t->uploaded.count(0), 0u);
  fs::remove(path);
}

TEST(SessionUploader, RetriesTransientFailure) {
  const auto path = write_temp("retry", 1024);  // 1 片
  auto t = std::make_shared<FakeUploadTransport>();
  t->fail_first_attempts = 2;  // 前两次失败, 第三次成功
  SessionUploader up(t, /*max_retries=*/3);

  const auto stats = up.upload(make_session(), path, 1024);
  EXPECT_TRUE(stats.ok);
  EXPECT_EQ(stats.uploaded, 1u);
  EXPECT_EQ(stats.attempts, 3u);  // 2 失败 + 1 成功
  fs::remove(path);
}

TEST(SessionUploader, FailsWhenRetriesExhausted) {
  const auto path = write_temp("perm", 1024);
  auto t = std::make_shared<FakeUploadTransport>();
  t->always_fail = true;
  SessionUploader up(t, /*max_retries=*/2);

  const auto stats = up.upload(make_session(), path, 1024);
  EXPECT_FALSE(stats.ok);
  EXPECT_FALSE(stats.error.empty());
  EXPECT_EQ(stats.attempts, 3u);  // max_retries+1
  fs::remove(path);
}

TEST(SessionUploader, CreateSessionFailureAborts) {
  const auto path = write_temp("nocreate", 1024);
  auto t = std::make_shared<FakeUploadTransport>();
  t->create_ok = false;
  SessionUploader up(t);

  const auto stats = up.upload(make_session(), path, 1024);
  EXPECT_FALSE(stats.ok);
  EXPECT_EQ(stats.uploaded, 0u);
  fs::remove(path);
}

TEST(SessionUploader, EmptyFileCompletesWithNoChunks) {
  const auto path = write_temp("empty", 0);
  auto t = std::make_shared<FakeUploadTransport>();
  SessionUploader up(t);

  const auto stats = up.upload(make_session(), path, 1024);
  EXPECT_TRUE(stats.ok);
  EXPECT_EQ(stats.total_chunks, 0u);
  EXPECT_EQ(stats.uploaded, 0u);
  fs::remove(path);
}
