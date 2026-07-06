// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 三维向量 (A03 标定数学基础)。
#ifndef CALIBRATION__VEC3_HPP_
#define CALIBRATION__VEC3_HPP_

#include <cmath>
#include <vector>

namespace calibration {

struct Vec3 {
  double x = 0.0;
  double y = 0.0;
  double z = 0.0;

  Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
  Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
  Vec3 operator*(double s) const { return {x * s, y * s, z * s}; }
  double dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
  double norm() const { return std::sqrt(dot(*this)); }
};

inline Vec3 mean(const std::vector<Vec3>& v) {
  if (v.empty()) return {};
  Vec3 s;
  for (const auto& e : v) s = s + e;
  return s * (1.0 / static_cast<double>(v.size()));
}

/// 各样本到均值的 RMS 距离 (噪声水平)。
inline double rms_dev(const std::vector<Vec3>& v, const Vec3& m) {
  if (v.empty()) return 0.0;
  double acc = 0.0;
  for (const auto& e : v) {
    const double d = (e - m).norm();
    acc += d * d;
  }
  return std::sqrt(acc / static_cast<double>(v.size()));
}

}  // namespace calibration

#endif  // CALIBRATION__VEC3_HPP_
