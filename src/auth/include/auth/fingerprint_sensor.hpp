// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 指纹传感器 HAL (A02 / IF-03): FPC1021 SPI / AS608 UART; 测试用模拟实现。
#ifndef AUTH__FINGERPRINT_SENSOR_HPP_
#define AUTH__FINGERPRINT_SENSOR_HPP_

#include <string>
#include <utility>

namespace auth {

class FingerprintSensor {
 public:
  virtual ~FingerprintSensor() = default;
  /// 采集并匹配, 返回匹配到的指纹模板 ID; 无匹配返回空串。
  virtual std::string capture() = 0;
  virtual std::string model() const = 0;
};

/// 模拟传感器: 预置下次返回的模板 ID。
class SimulatedFingerprint : public FingerprintSensor {
 public:
  std::string capture() override { return next_template_; }
  std::string model() const override { return "simulated"; }
  void set_next(std::string template_id) { next_template_ = std::move(template_id); }

 private:
  std::string next_template_;
};

}  // namespace auth

#endif  // AUTH__FINGERPRINT_SENSOR_HPP_
