// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include <filesystem>
#include <string>

#include "auth/operator_store.hpp"

namespace fs = std::filesystem;
using namespace auth;

namespace {
Operator make(const std::string& id, const std::string& name,
              const std::string& fp, const std::string& badge) {
  Operator o;
  o.operator_id = id;
  o.name = name;
  o.role = "operator";
  o.fp_template_id = fp;
  o.badge_id = badge;
  return o;
}
}  // namespace

TEST(OperatorStore, UpsertAndLookup) {
  OperatorStore s;
  s.upsert(make("EMP-001", "Alice", "FP1", "BADGE1"));
  EXPECT_EQ(s.size(), 1u);
  ASSERT_TRUE(s.by_id("EMP-001").has_value());
  EXPECT_EQ(s.by_id("EMP-001")->name, "Alice");
  EXPECT_EQ(s.by_fp("FP1")->operator_id, "EMP-001");
  EXPECT_EQ(s.by_badge("BADGE1")->operator_id, "EMP-001");
  EXPECT_FALSE(s.by_fp("nope").has_value());
}

TEST(OperatorStore, EmptyFpNotMatched) {
  OperatorStore s;
  s.upsert(make("EMP-002", "Bob", "", ""));  // 未录指纹
  EXPECT_FALSE(s.by_fp("").has_value());
}

TEST(OperatorStore, SortedByName) {
  OperatorStore s;
  s.upsert(make("E3", "Charlie", "", ""));
  s.upsert(make("E1", "Alice", "", ""));
  s.upsert(make("E2", "Bob", "", ""));
  const auto list = s.list_sorted_by_name();
  ASSERT_EQ(list.size(), 3u);
  EXPECT_EQ(list[0].name, "Alice");
  EXPECT_EQ(list[1].name, "Bob");
  EXPECT_EQ(list[2].name, "Charlie");
}

TEST(OperatorStore, Remove) {
  OperatorStore s;
  s.upsert(make("EMP-001", "Alice", "", ""));
  EXPECT_TRUE(s.remove("EMP-001"));
  EXPECT_FALSE(s.remove("EMP-001"));
  EXPECT_EQ(s.size(), 0u);
}

TEST(OperatorStore, PersistRoundTrip) {
  const auto path = (fs::temp_directory_path() /
                     ("ops_" + std::to_string(::getpid()) + ".csv"))
                        .string();
  OperatorStore a;
  a.upsert(make("EMP-001", "Alice Wang", "FP1", "B1"));  // 含空格
  a.upsert(make("EMP-002", "Bob", "FP2", "B2"));
  ASSERT_TRUE(a.save_csv(path));

  OperatorStore b;
  ASSERT_TRUE(b.load_csv(path));
  EXPECT_EQ(b.size(), 2u);
  EXPECT_EQ(b.by_id("EMP-001")->name, "Alice Wang");
  EXPECT_EQ(b.by_fp("FP2")->operator_id, "EMP-002");
  fs::remove(path);
}
