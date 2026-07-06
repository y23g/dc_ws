// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include <filesystem>
#include <string>

#include "storage_manager/buffered_recorder.hpp"

#define MCAP_COMPRESSION_NO_ZSTD
#include "mcap/reader.hpp"

namespace fs = std::filesystem;
using namespace storage_manager;
using edge_agent_core::McapFrame;
using edge_agent_core::McapSchema;

namespace {
McapFrame frame_at(uint32_t seq) {
  McapFrame f;
  f.topic = "/fake/data";
  f.grtc_ts_ns = 1000 + seq * 10ull;
  f.seq = seq;
  f.payload.assign(16, std::byte{0x42});
  return f;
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

TEST(BufferedRecorder, DrainsAllFramesToMcap) {
  const auto dir = fs::temp_directory_path() /
                   ("rec_" + std::to_string(::getpid()));
  RecorderConfig cfg;
  cfg.writer.directory = dir.string();
  cfg.queue_capacity = 256;
  cfg.resume_index_path = (dir / "resume.idx").string();

  BufferedRecorder rec(cfg);
  rec.add_schema("/fake/data", {"fake/Data", "ros2msg", "uint8[] data\n"});
  ASSERT_TRUE(rec.start());

  constexpr int kN = 500;
  for (int i = 0; i < kN; ++i) {
    while (!rec.submit(frame_at(static_cast<uint32_t>(i)))) {
      std::this_thread::yield();
    }
  }
  rec.stop();

  EXPECT_EQ(rec.frames_written(), static_cast<uint64_t>(kN));
  EXPECT_EQ(rec.frames_dropped(), 0u);

  // 校验落盘文件 + 断点索引。
  ResumeIndex idx;
  ASSERT_TRUE(idx.load(cfg.resume_index_path));
  size_t total = 0;
  for (const auto& path : idx.complete_files()) total += count_messages(path);
  EXPECT_EQ(total, static_cast<size_t>(kN));
  EXPECT_FALSE(idx.incomplete_file().has_value());

  fs::remove_all(dir);
}
