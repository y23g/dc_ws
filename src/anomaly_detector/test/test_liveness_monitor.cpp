// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include "anomaly_detector/liveness_monitor.hpp"

using namespace anomaly_detector;

constexpr int64_t kSec = 1'000'000'000;

TEST(LivenessMonitor, AliveWithinTimeout) {
  LivenessMonitor m;
  m.watch("GLASSES", 3 * kSec, 0);
  m.heartbeat("GLASSES", 2 * kSec);
  auto ev = m.check(3 * kSec);  // 3-2=1s < 3s
  EXPECT_TRUE(ev.empty());
  EXPECT_TRUE(m.is_alive("GLASSES"));
}

TEST(LivenessMonitor, TimesOutAfterSilence) {
  LivenessMonitor m;
  m.watch("BAND-L", 3 * kSec, 0);
  auto ev = m.check(4 * kSec);  // 无心跳 4s > 3s
  ASSERT_EQ(ev.size(), 1u);
  EXPECT_TRUE(ev[0].timed_out);
  EXPECT_EQ(ev[0].name, "BAND-L");
  EXPECT_FALSE(m.is_alive("BAND-L"));
}

TEST(LivenessMonitor, EdgeFiresOnce) {
  LivenessMonitor m;
  m.watch("X", 1 * kSec, 0);
  EXPECT_EQ(m.check(5 * kSec).size(), 1u);  // 首次超时
  EXPECT_TRUE(m.check(6 * kSec).empty());   // 持续超时不重复
}

TEST(LivenessMonitor, RecoversOnHeartbeat) {
  LivenessMonitor m;
  m.watch("X", 1 * kSec, 0);
  m.check(5 * kSec);                 // 超时
  ASSERT_FALSE(m.is_alive("X"));
  m.heartbeat("X", 5 * kSec);        // 恢复心跳
  auto ev = m.check(5 * kSec);
  ASSERT_EQ(ev.size(), 1u);
  EXPECT_TRUE(ev[0].recovered);
  EXPECT_TRUE(m.is_alive("X"));
}

TEST(LivenessMonitor, MultipleEntities) {
  LivenessMonitor m;
  m.watch("A", 1 * kSec, 0);
  m.watch("B", 1 * kSec, 0);
  m.heartbeat("A", 5 * kSec);  // A 活, B 静默
  auto ev = m.check(5 * kSec);
  ASSERT_EQ(ev.size(), 1u);
  EXPECT_EQ(ev[0].name, "B");
  EXPECT_TRUE(ev[0].timed_out);
}

TEST(LivenessMonitor, HeartbeatUnknownIgnored) {
  LivenessMonitor m;
  m.heartbeat("ghost", 1 * kSec);  // 未 watch, 不崩
  EXPECT_FALSE(m.is_alive("ghost"));
}
