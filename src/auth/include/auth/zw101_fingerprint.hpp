// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// Zw101Fingerprint: ZW101 模组对 FingerprintSensor 接口的硬件实现
#ifndef AUTH__ZW101_FINGERPRINT_HPP_
#define AUTH__ZW101_FINGERPRINT_HPP_

#include <string>

#include "auth/fingerprint_sensor.hpp"
#include "auth/zw101_driver.hpp"

namespace auth {

// Zw101Fingerprint 是 FingerprintSensor 的真实硬件实现.
// 内部委托 Zw101Driver 做 UART 通信. 调用方传入 Driver 指针 (而非所有权),
// Driver 的生命周期由 node 管理.
class Zw101Fingerprint : public FingerprintSensor {
 public:
  explicit Zw101Fingerprint(Zw101Driver* drv) : drv_(drv) {}

  // capture: 阻塞, 等待手指, 采图, 生成特征存到 CharBuffer1.
  // 成功返回 "1" (CharBuffer1 标识), 失败返回空串.
  std::string capture() override;
  std::string model() const override { return "zw101"; }
 private:
  Zw101Driver* drv_;
};

}  // namespace auth

#endif  // AUTH__ZW101_FINGERPRINT_HPP_
