// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include "time_sync/simulated_clock_source.hpp"
#include "time_sync/sync_monitor.hpp"

using namespace time_sync;

namespace {
ClockSample at(int64_t offset_ns, bool valid = true) {
  ClockSample s;
  s.master_id = 1;
  s.offset_ns = offset_ns;
  s.valid = valid;
  return s;
}
}  // namespace

TEST(SyncMonitor, InSyncBelowThreshold) {
  SyncMonitor m(1'000'000);
  auto e = m.evaluate(at(500'000));  // 0.5ms < 1ms
  EXPECT_TRUE(e.in_sync);
  EXPECT_FALSE(e.alert_raised);
  EXPECT_FALSE(m.in_alert());
}

TEST(SyncMonitor, RaisesOnceWhenDrifts) {
  SyncMonitor m(1'000'000);
  EXPECT_TRUE(m.evaluate(at(100'000)).in_sync);

  auto e1 = m.evaluate(at(2'000'000));  // 2ms 失步
  EXPECT_FALSE(e1.in_sync);
  EXPECT_TRUE(e1.alert_raised);
  EXPECT_TRUE(m.in_alert());

  // 持续失步不重复 raise (迟滞)。
  auto e2 = m.evaluate(at(3'000'000));
  EXPECT_FALSE(e2.alert_raised);
  EXPECT_FALSE(e2.alert_cleared);
}

TEST(SyncMonitor, ClearsWhenRecovered) {
  SyncMonitor m(1'000'000);
  m.evaluate(at(5'000'000));            // 进入失步
  ASSERT_TRUE(m.in_alert());
  auto e = m.evaluate(at(200'000));     // 恢复
  EXPECT_TRUE(e.in_sync);
  EXPECT_TRUE(e.alert_cleared);
  EXPECT_FALSE(m.in_alert());
}

TEST(SyncMonitor, NegativeOffsetUsesAbs) {
  SyncMonitor m(1'000'000);
  EXPECT_FALSE(m.evaluate(at(-2'000'000)).in_sync);  // -2ms 也算失步
}

TEST(SyncMonitor, InvalidSampleIsOutOfSync) {
  SyncMonitor m(1'000'000);
  auto e = m.evaluate(at(0, /*valid=*/false));
  EXPECT_FALSE(e.in_sync);
  EXPECT_TRUE(e.alert_raised);
}

TEST(SimulatedClockSource, ProducesValidSamplesNearBase) {
  SimulatedClockSource src(1, 300'000, 2);
  auto s = src.sample();
  EXPECT_TRUE(s.valid);
  EXPECT_EQ(s.master_id, 1);
  EXPECT_LE(std::llabs(s.offset_ns - 300'000), 100);
  EXPECT_GT(s.grtc_ts_ns, 0u);
}

TEST(SimulatedClockSource, SetOffsetInjectsDrift) {
  SimulatedClockSource src(1, 0, 0);
  src.set_offset(5'000'000);
  SyncMonitor m;
  EXPECT_FALSE(m.evaluate(src.sample()).in_sync);
}
