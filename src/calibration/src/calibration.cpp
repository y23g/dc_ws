// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "calibration/calibration.hpp"

#include <fstream>
#include <sstream>

namespace calibration {

CalibrationCollector::CalibrationCollector(size_t min_samples)
    : min_samples_(min_samples) {}

void CalibrationCollector::begin() {
  step_ = CalStep::kTPose;
  accel_.clear();
  gyro_.clear();
  mag_.clear();
  flex_.clear();
  force_.clear();
}

void CalibrationCollector::add_tpose(const Vec3& accel, const Vec3& gyro,
                                     const Vec3& mag) {
  if (step_ != CalStep::kTPose) return;
  accel_.push_back(accel);
  gyro_.push_back(gyro);
  mag_.push_back(mag);
}

bool CalibrationCollector::finish_tpose() {
  if (step_ != CalStep::kTPose || accel_.size() < min_samples_) return false;
  step_ = CalStep::kFist;
  return true;
}

void CalibrationCollector::add_fist(const std::vector<double>& flex,
                                    const std::vector<double>& force) {
  if (step_ != CalStep::kFist) return;
  flex_.push_back(flex);
  force_.push_back(force);
}

bool CalibrationCollector::finish_fist() {
  if (step_ != CalStep::kFist || flex_.size() < min_samples_) return false;
  step_ = CalStep::kDone;
  return true;
}

CalibrationResult CalibrationCollector::compute() const {
  CalibrationResult r;
  if (step_ != CalStep::kDone) return r;

  const GravityResult g = compute_gravity(accel_);
  r.gravity = g.gravity;
  r.gravity_mag = g.magnitude;
  r.tilt_deg = g.tilt_deg;
  r.gyro_bias = gyro_bias(gyro_);
  const MagResult m = compute_mag_ref(mag_);
  r.mag_ref = m.unit;
  r.heading_deg = m.heading_deg;
  r.flex_baseline = channel_baseline(flex_);
  r.force_baseline = channel_baseline(force_);

  // 质量: 以加速度噪声为主 (静止时应很小, scale=0.5 m/s²)。
  const double accel_dev = rms_dev(accel_, g.gravity);
  r.quality = quality_score(accel_dev, 0.5);
  r.valid = true;
  return r;
}

bool CalibrationResult::save(const std::string& path) const {
  std::ofstream f(path, std::ios::trunc);
  if (!f) return false;
  f << "gravity " << gravity.x << ' ' << gravity.y << ' ' << gravity.z << '\n';
  f << "gravity_mag " << gravity_mag << '\n';
  f << "tilt_deg " << tilt_deg << '\n';
  f << "gyro_bias " << gyro_bias.x << ' ' << gyro_bias.y << ' ' << gyro_bias.z << '\n';
  f << "mag_ref " << mag_ref.x << ' ' << mag_ref.y << ' ' << mag_ref.z << '\n';
  f << "heading_deg " << heading_deg << '\n';
  f << "quality " << quality << '\n';
  return static_cast<bool>(f);
}

bool CalibrationResult::load(const std::string& path) {
  std::ifstream f(path);
  if (!f) return false;
  std::string key;
  while (f >> key) {
    if (key == "gravity") {
      f >> gravity.x >> gravity.y >> gravity.z;
    } else if (key == "gravity_mag") {
      f >> gravity_mag;
    } else if (key == "tilt_deg") {
      f >> tilt_deg;
    } else if (key == "gyro_bias") {
      f >> gyro_bias.x >> gyro_bias.y >> gyro_bias.z;
    } else if (key == "mag_ref") {
      f >> mag_ref.x >> mag_ref.y >> mag_ref.z;
    } else if (key == "heading_deg") {
      f >> heading_deg;
    } else if (key == "quality") {
      f >> quality;
    }
  }
  valid = true;
  return true;
}

}  // namespace calibration
