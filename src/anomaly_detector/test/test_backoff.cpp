// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include "anomaly_detector/backoff.hpp"

using anomaly_detector::ExponentialBackoff;

TEST(Backoff, Doubles) {
  ExponentialBackoff b(500, 30000, 2.0);
  EXPECT_EQ(b.next_ms(), 500);
  EXPECT_EQ(b.next_ms(), 1000);
  EXPECT_EQ(b.next_ms(), 2000);
  EXPECT_EQ(b.next_ms(), 4000);
}

TEST(Backoff, CapsAtMax) {
  ExponentialBackoff b(1000, 4000, 2.0);
  EXPECT_EQ(b.next_ms(), 1000);
  EXPECT_EQ(b.next_ms(), 2000);
  EXPECT_EQ(b.next_ms(), 4000);
  EXPECT_EQ(b.next_ms(), 4000);  // 封顶
}

TEST(Backoff, ResetsToBase) {
  ExponentialBackoff b(500, 30000, 2.0);
  b.next_ms();
  b.next_ms();
  b.reset();
  EXPECT_EQ(b.current_ms(), 500);
  EXPECT_EQ(b.next_ms(), 500);
}
