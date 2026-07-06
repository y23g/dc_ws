// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include <vector>

#include "calibration/algorithms.hpp"

using namespace calibration;

TEST(Vec3, MeanAndNorm) {
  std::vector<Vec3> v = {{0, 0, 0}, {2, 4, 6}};
  const Vec3 m = mean(v);
  EXPECT_DOUBLE_EQ(m.x, 1.0);
  EXPECT_DOUBLE_EQ(m.z, 3.0);
  EXPECT_NEAR(Vec3({3, 4, 0}).norm(), 5.0, 1e-9);
}

TEST(Gravity, LevelDeviceNearZeroTilt) {
  std::vector<Vec3> a(100, {0.0, 0.0, 9.81});
  const auto g = compute_gravity(a);
  EXPECT_NEAR(g.magnitude, 9.81, 1e-6);
  EXPECT_NEAR(g.tilt_deg, 0.0, 1e-6);
}

TEST(Gravity, TiltedDevice) {
  // 重力分量在 X 上 → 明显倾斜。
  std::vector<Vec3> a(50, {9.81, 0.0, 0.0});
  const auto g = compute_gravity(a);
  EXPECT_NEAR(g.tilt_deg, 90.0, 1e-3);
}

TEST(GyroBias, MeanIsBias) {
  std::vector<Vec3> gyro = {{0.01, -0.02, 0.0}, {0.03, 0.0, 0.0}};
  const Vec3 b = gyro_bias(gyro);
  EXPECT_NEAR(b.x, 0.02, 1e-9);
  EXPECT_NEAR(b.y, -0.01, 1e-9);
}

TEST(Mag, Heading) {
  std::vector<Vec3> mag(10, {1.0, 0.0, 0.0});  // 指向 +X → 航向 0
  const auto m = compute_mag_ref(mag);
  EXPECT_NEAR(m.heading_deg, 0.0, 1e-6);
  EXPECT_NEAR(m.unit.norm(), 1.0, 1e-9);
}

TEST(Baseline, PerChannelMean) {
  std::vector<std::vector<double>> s = {{1, 10}, {3, 20}};
  const auto b = channel_baseline(s);
  ASSERT_EQ(b.size(), 2u);
  EXPECT_DOUBLE_EQ(b[0], 2.0);
  EXPECT_DOUBLE_EQ(b[1], 15.0);
}

TEST(Quality, HighForLowNoise) {
  EXPECT_NEAR(quality_score(0.0, 0.5), 100.0, 1e-9);
  EXPECT_NEAR(quality_score(0.5, 0.5), 0.0, 1e-9);
  EXPECT_NEAR(quality_score(0.25, 0.5), 50.0, 1e-9);
  EXPECT_DOUBLE_EQ(quality_score(1.0, 0.5), 0.0);  // 封顶
}
