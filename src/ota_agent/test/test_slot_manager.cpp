// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include <filesystem>
#include <string>

#include "ota_agent/slot_manager.hpp"

namespace fs = std::filesystem;
using namespace ota_agent;

TEST(SlotManager, InitialActiveA) {
  SlotManager s;
  EXPECT_EQ(s.active(), Slot::kA);
  EXPECT_EQ(s.inactive(), Slot::kB);
  EXPECT_FALSE(s.update_pending());
}

TEST(SlotManager, ConfirmSwitchesSlot) {
  SlotManager s;
  s.begin_update();
  EXPECT_TRUE(s.update_pending());
  s.confirm_boot();
  EXPECT_EQ(s.active(), Slot::kB);
  EXPECT_FALSE(s.update_pending());
  EXPECT_EQ(s.inactive(), Slot::kA);
}

TEST(SlotManager, RollbackKeepsActive) {
  SlotManager s;
  s.begin_update();
  s.rollback();
  EXPECT_EQ(s.active(), Slot::kA);  // 未切换
  EXPECT_FALSE(s.update_pending());
}

TEST(SlotManager, AutoRollbackAfterMaxAttempts) {
  SlotManager s("", /*max_boot_attempts=*/2);
  s.begin_update();
  EXPECT_TRUE(s.record_boot_attempt());   // 1
  EXPECT_TRUE(s.record_boot_attempt());   // 2
  EXPECT_FALSE(s.record_boot_attempt());  // 3 > 2 → 回滚
  EXPECT_EQ(s.active(), Slot::kA);
  EXPECT_FALSE(s.update_pending());
}

TEST(SlotManager, PersistAndReload) {
  const auto path = (fs::temp_directory_path() /
                     ("slot_" + std::to_string(::getpid()) + ".state"))
                        .string();
  {
    SlotManager s(path);
    s.begin_update();
    s.confirm_boot();  // active=B
  }
  SlotManager s2(path);
  ASSERT_TRUE(s2.load());
  EXPECT_EQ(s2.active(), Slot::kB);
  fs::remove(path);
}
