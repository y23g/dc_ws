// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include <filesystem>
#include <string>

#include "storage_manager/resume_index.hpp"

namespace fs = std::filesystem;
using namespace storage_manager;

TEST(ResumeIndex, TracksWritingAndComplete) {
  ResumeIndex idx;
  idx.mark_writing("rec_001.mcap");
  idx.mark_complete("rec_001.mcap", 1234);
  idx.mark_writing("rec_002.mcap");  // 崩溃残留

  EXPECT_EQ(idx.complete_files().size(), 1u);
  ASSERT_TRUE(idx.incomplete_file().has_value());
  EXPECT_EQ(idx.incomplete_file().value(), "rec_002.mcap");
}

TEST(ResumeIndex, NoIncompleteWhenAllDone) {
  ResumeIndex idx;
  idx.mark_writing("a.mcap");
  idx.mark_complete("a.mcap", 10);
  EXPECT_FALSE(idx.incomplete_file().has_value());
}

TEST(ResumeIndex, PersistAndReload) {
  const auto path = (fs::temp_directory_path() /
                     ("resume_" + std::to_string(::getpid()) + ".idx"))
                        .string();
  ResumeIndex a;
  a.mark_complete("rec_001.mcap", 4096);
  a.mark_writing("rec_002.mcap");
  ASSERT_TRUE(a.save(path));

  ResumeIndex b;
  ASSERT_TRUE(b.load(path));
  EXPECT_EQ(b.entries().size(), 2u);
  EXPECT_EQ(b.complete_files().size(), 1u);
  EXPECT_EQ(b.incomplete_file().value(), "rec_002.mcap");

  fs::remove(path);
}
