// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "calibration/algorithms.hpp"

#include <algorithm>
#include <cmath>

namespace calibration {

namespace {
constexpr double kRad2Deg = 180.0 / M_PI;
}

GravityResult compute_gravity(const std::vector<Vec3>& accel) {
  GravityResult r;
  if (accel.empty()) return r;
  r.gravity = mean(accel);
  r.magnitude = r.gravity.norm();
  if (r.magnitude > 1e-9) {
    const double cos_t = std::abs(r.gravity.z) / r.magnitude;
    r.tilt_deg = std::acos(std::min(1.0, cos_t)) * kRad2Deg;
  }
  return r;
}

Vec3 gyro_bias(const std::vector<Vec3>& gyro) { return mean(gyro); }

MagResult compute_mag_ref(const std::vector<Vec3>& mag) {
  MagResult r;
  if (mag.empty()) return r;
  const Vec3 m = mean(mag);
  const double n = m.norm();
  if (n > 1e-9) r.unit = m * (1.0 / n);
  r.heading_deg = std::atan2(m.y, m.x) * kRad2Deg;
  return r;
}

std::vector<double> channel_baseline(
    const std::vector<std::vector<double>>& samples) {
  if (samples.empty()) return {};
  const size_t ch = samples.front().size();
  std::vector<double> sum(ch, 0.0);
  size_t valid = 0;
  for (const auto& s : samples) {
    if (s.size() != ch) continue;
    for (size_t i = 0; i < ch; ++i) sum[i] += s[i];
    ++valid;
  }
  if (valid == 0) return std::vector<double>(ch, 0.0);
  for (auto& v : sum) v /= static_cast<double>(valid);
  return sum;
}

double quality_score(double dev, double scale) {
  if (scale <= 0.0) return dev <= 0.0 ? 100.0 : 0.0;
  const double s = 100.0 * (1.0 - dev / scale);
  return std::max(0.0, std::min(100.0, s));
}

}  // namespace calibration
