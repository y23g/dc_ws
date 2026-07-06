// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 块设备在位检测 HAL (S06): 真机用 udev/sysfs; 此处用路径存在性轮询。
#ifndef SD_HOTSWAP__BLOCK_DEVICE_HPP_
#define SD_HOTSWAP__BLOCK_DEVICE_HPP_

#include <string>

namespace sd_hotswap {

class BlockDevice {
 public:
  virtual ~BlockDevice() = default;
  /// 设备是否在位 (如 /dev/mmcblk1 是否存在)。
  virtual bool present() = 0;
  virtual std::string name() const = 0;
};

/// 基于路径存在性的实现 (开发/测试)。真机可替换为 libudev 监听。
class PathBlockDevice : public BlockDevice {
 public:
  explicit PathBlockDevice(std::string dev_path)
      : dev_path_(std::move(dev_path)) {}
  bool present() override;
  std::string name() const override { return dev_path_; }

 private:
  std::string dev_path_;
};

}  // namespace sd_hotswap

#endif  // SD_HOTSWAP__BLOCK_DEVICE_HPP_
