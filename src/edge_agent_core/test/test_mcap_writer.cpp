// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <string>

#include "edge_agent_core/mcap_writer.hpp"
#include "fakes.hpp"

#define MCAP_COMPRESSION_NO_ZSTD
#include "mcap/reader.hpp"

namespace fs = std::filesystem;
using namespace edge_agent_core;

namespace {

McapSchema fake_schema() {
  return {"fake/Data", "ros2msg", "uint64 ts\nuint32 seq\n"};
}

McapFrame frame_at(uint64_t ts, uint32_t seq, size_t pad = 0) {
  McapFrame f;
  f.topic = "/fake/data";
  f.grtc_ts_ns = ts;
  f.seq = seq;
  f.payload = make_payload(ts, seq, pad);
  return f;
}

fs::path unique_dir(const std::string& tag) {
  return fs::temp_directory_path() /
         ("eac_mcap_" + tag + "_" + std::to_string(::getpid()) + "_" +
          std::to_string(reinterpret_cast<uintptr_t>(&tag)));
}

size_t count_messages(const std::string& path) {
  mcap::McapReader reader;
  if (!reader.open(path).ok()) return 0;
  size_t n = 0;
  auto view = reader.readMessages();
  for (auto it = view.begin(); it != view.end(); ++it) ++n;
  reader.close();
  return n;
}

}  // namespace

TEST(McapWriter, WriteAndReadBack) {
  const auto dir = unique_dir("rw");
  McapWriterConfig cfg;
  cfg.directory = dir.string();
  McapBufferWriter w(cfg);
  ASSERT_TRUE(w.open());
  ASSERT_TRUE(w.register_schema("/fake/data", fake_schema()));

  constexpr int kN = 100;
  for (int i = 0; i < kN; ++i) {
    ASSERT_TRUE(w.write(frame_at(1000 + i * 10, i)));
  }
  w.close();

  ASSERT_EQ(w.frames_written(), static_cast<uint64_t>(kN));
  ASSERT_EQ(w.files().size(), 1u);
  EXPECT_EQ(count_messages(w.files().front()), static_cast<size_t>(kN));

  fs::remove_all(dir);
}

TEST(McapWriter, RejectsUnregisteredTopic) {
  const auto dir = unique_dir("unreg");
  McapWriterConfig cfg;
  cfg.directory = dir.string();
  McapBufferWriter w(cfg);
  ASSERT_TRUE(w.open());

  McapFrame f = frame_at(1, 0);
  f.topic = "/unknown";
  EXPECT_FALSE(w.write(f));
  EXPECT_EQ(w.frames_written(), 0u);

  fs::remove_all(dir);
}

TEST(McapWriter, RotatesOnByteLimit) {
  const auto dir = unique_dir("rot");
  McapWriterConfig cfg;
  cfg.directory = dir.string();
  cfg.rotate_bytes = 4 * 1024;  // 强制小阈值触发轮转
  cfg.chunk_size = 1024;
  McapBufferWriter w(cfg);
  ASSERT_TRUE(w.open());
  ASSERT_TRUE(w.register_schema("/fake/data", fake_schema()));

  // 每帧 payload 512B, 写满数 KB 必然轮转。
  for (int i = 0; i < 60; ++i) {
    ASSERT_TRUE(w.write(frame_at(1000 + i * 10, i, /*pad=*/500)));
  }
  w.close();

  EXPECT_GT(w.files().size(), 1u);
  size_t total = 0;
  for (const auto& f : w.files()) total += count_messages(f);
  EXPECT_EQ(total, 60u);

  fs::remove_all(dir);
}

TEST(McapWriter, DetectsSeqGap) {
  const auto dir = unique_dir("gap");
  McapWriterConfig cfg;
  cfg.directory = dir.string();
  McapBufferWriter w(cfg);
  ASSERT_TRUE(w.open());
  ASSERT_TRUE(w.register_schema("/fake/data", fake_schema()));

  ASSERT_TRUE(w.write(frame_at(1000, 0)));
  ASSERT_TRUE(w.write(frame_at(1010, 1)));
  ASSERT_TRUE(w.write(frame_at(1020, 5)));  // seq 跳 1→5
  ASSERT_TRUE(w.write(frame_at(1030, 6)));
  w.close();

  EXPECT_EQ(w.gaps_detected(), 1u);

  fs::remove_all(dir);
}
