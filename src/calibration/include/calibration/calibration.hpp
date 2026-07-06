// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 标定流程与结果 (A03.1 协议采集 + A03.2 结果持久化)。
#ifndef CALIBRATION__CALIBRATION_HPP_
#define CALIBRATION__CALIBRATION_HPP_

#include <string>
#include <vector>

#include "calibration/algorithms.hpp"
#include "calibration/vec3.hpp"

namespace calibration {

enum class CalStep { kIdle, kTPose, kFist, kDone };

struct CalibrationResult {
  Vec3 gravity;
  double gravity_mag = 0;
  double tilt_deg = 0;
  Vec3 gyro_bias;
  Vec3 mag_ref;
  double heading_deg = 0;
  std::vector<double> flex_baseline;
  std::vector<double> force_baseline;
  double quality = 0;  ///< 综合质量分 0~100
  bool valid = false;

  bool save(const std::string& path) const;
  bool load(const std::string& path);
};

/// 两步标定协议: T-Pose (重力/零偏/磁北) → 握拳 (力/弯曲基线)。
class CalibrationCollector {
 public:
  explicit CalibrationCollector(size_t min_samples = 50);

  void begin();  // → kTPose
  CalStep step() const { return step_; }

  void add_tpose(const Vec3& accel, const Vec3& gyro, const Vec3& mag);
  bool finish_tpose();  // 样本足够 → kFist, 返回 true

  void add_fist(const std::vector<double>& flex, const std::vector<double>& force);
  bool finish_fist();  // → kDone

  CalibrationResult compute() const;

 private:
  size_t min_samples_;
  CalStep step_ = CalStep::kIdle;
  std::vector<Vec3> accel_, gyro_, mag_;
  std::vector<std::vector<double>> flex_, force_;
};

}  // namespace calibration

#endif  // CALIBRATION__CALIBRATION_HPP_
