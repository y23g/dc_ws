// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include <string>

#include "monitor/system_stats.hpp"

using namespace monitor;

TEST(ProcStat, ParsesCpuLine) {
  CpuTimes t{};
  ASSERT_TRUE(parse_proc_stat("cpu  100 0 50 800 50 0 0 0 0 0\n", &t));
  EXPECT_EQ(t.idle, 850u);            // idle 800 + iowait 50
  EXPECT_EQ(t.total, 1000u);
}

TEST(ProcStat, RejectsNonCpu) {
  CpuTimes t{};
  EXPECT_FALSE(parse_proc_stat("intr 123 456", &t));
}

TEST(CpuPct, ComputesBusyFraction) {
  CpuTimes prev{850, 1000};
  CpuTimes cur{1700, 2000};  // dt=1000, didle=850 → busy=150 → 15%
  EXPECT_NEAR(cpu_pct(prev, cur), 15.0, 0.001);
}

TEST(CpuPct, ZeroIntervalSafe) {
  CpuTimes same{100, 200};
  EXPECT_EQ(cpu_pct(same, same), 0.0);
}

TEST(MemInfo, ComputesUsedPercent) {
  const std::string mi =
      "MemTotal:       1000 kB\n"
      "MemFree:         200 kB\n"
      "MemAvailable:    250 kB\n";
  double pct = 0;
  ASSERT_TRUE(parse_meminfo(mi, &pct));
  EXPECT_NEAR(pct, 75.0, 0.001);  // 1 - 250/1000
}

TEST(MemInfo, RejectsMissingFields) {
  double pct = 0;
  EXPECT_FALSE(parse_meminfo("MemFree: 100 kB\n", &pct));
}

TEST(DiskFree, PositiveOnTmp) {
  EXPECT_GT(disk_free_gb("/tmp"), 0.0);
}

TEST(DiskFree, NegativeOnBadPath) {
  EXPECT_LT(disk_free_gb("/nonexistent/path/xyz"), 0.0);
}

TEST(Collector, SamplesReadProc) {
  SystemStatsCollector c("/tmp");
  auto s = c.sample();
  EXPECT_TRUE(s.valid);
  EXPECT_GT(s.storage_free_gb, 0.0);
  EXPECT_LE(s.mem_pct, 100);
}
