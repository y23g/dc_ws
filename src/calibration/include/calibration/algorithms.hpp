// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 标定算法 (A03.2): 重力对齐 / 零偏 / 磁北 / 基线 / 质量评分。
#ifndef CALIBRATION__ALGORITHMS_HPP_
#define CALIBRATION__ALGORITHMS_HPP_

#include <vector>

#include "calibration/vec3.hpp"

namespace calibration {

struct GravityResult {
  Vec3 gravity;          ///< 平均重力矢量
  double magnitude = 0;  ///< |g|, 应接近 9.81
  double tilt_deg = 0;   ///< 与竖直 (Z 轴) 夹角
};

/// 设备在 T-Pose 静止时由加速度均值估计重力与倾角。
GravityResult compute_gravity(const std::vector<Vec3>& accel);

/// 陀螺仪静止零偏 = 样本均值。
Vec3 gyro_bias(const std::vector<Vec3>& gyro);

struct MagResult {
  Vec3 unit;             ///< 归一化磁场参考向量
  double heading_deg = 0; ///< 水平航向 atan2(y, x)
};
MagResult compute_mag_ref(const std::vector<Vec3>& mag);

/// 多通道基线 = 每通道样本均值。samples[i] 为第 i 次采样的各通道读数。
std::vector<double> channel_baseline(const std::vector<std::vector<double>>& samples);

/// 噪声 → 质量分 0~100: dev=0 得 100; dev>=scale 得 0。
double quality_score(double dev, double scale);

}  // namespace calibration

#endif  // CALIBRATION__ALGORITHMS_HPP_
