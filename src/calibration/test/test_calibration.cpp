// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include <filesystem>
#include <string>

#include "calibration/calibration.hpp"

namespace fs = std::filesystem;
using namespace calibration;

namespace {
void collect_tpose(CalibrationCollector* c, int n) {
  for (int i = 0; i < n; ++i) {
    c->add_tpose({0.0, 0.0, 9.81}, {0.001, 0.0, 0.0}, {1.0, 0.0, 0.0});
  }
}
void collect_fist(CalibrationCollector* c, int n) {
  for (int i = 0; i < n; ++i) c->add_fist({100, 200}, {500, 600, 700});
}
}  // namespace

TEST(CalibrationCollector, FullFlow) {
  CalibrationCollector c(/*min_samples=*/10);
  EXPECT_EQ(c.step(), CalStep::kIdle);
  c.begin();
  EXPECT_EQ(c.step(), CalStep::kTPose);

  collect_tpose(&c, 20);
  ASSERT_TRUE(c.finish_tpose());
  EXPECT_EQ(c.step(), CalStep::kFist);

  collect_fist(&c, 20);
  ASSERT_TRUE(c.finish_fist());
  EXPECT_EQ(c.step(), CalStep::kDone);

  const auto r = c.compute();
  EXPECT_TRUE(r.valid);
  EXPECT_NEAR(r.gravity_mag, 9.81, 1e-3);
  EXPECT_NEAR(r.tilt_deg, 0.0, 1e-3);
  EXPECT_GT(r.quality, 95.0);  // 无噪声样本 → 高质量
  ASSERT_EQ(r.flex_baseline.size(), 2u);
  EXPECT_DOUBLE_EQ(r.flex_baseline[0], 100.0);
  EXPECT_DOUBLE_EQ(r.force_baseline[2], 700.0);
}

TEST(CalibrationCollector, InsufficientSamplesBlocks) {
  CalibrationCollector c(50);
  c.begin();
  collect_tpose(&c, 10);  // < 50
  EXPECT_FALSE(c.finish_tpose());
  EXPECT_EQ(c.step(), CalStep::kTPose);
}

TEST(CalibrationCollector, ComputeBeforeDoneInvalid) {
  CalibrationCollector c(10);
  c.begin();
  EXPECT_FALSE(c.compute().valid);
}

TEST(CalibrationResult, PersistRoundTrip) {
  CalibrationCollector c(10);
  c.begin();
  collect_tpose(&c, 15);
  c.finish_tpose();
  collect_fist(&c, 15);
  c.finish_fist();
  const auto r = c.compute();

  const auto path = (fs::temp_directory_path() /
                     ("cal_" + std::to_string(::getpid()) + ".txt"))
                        .string();
  ASSERT_TRUE(r.save(path));
  CalibrationResult loaded;
  ASSERT_TRUE(loaded.load(path));
  EXPECT_NEAR(loaded.gravity_mag, r.gravity_mag, 1e-6);
  EXPECT_NEAR(loaded.quality, r.quality, 1e-6);
  fs::remove(path);
}
