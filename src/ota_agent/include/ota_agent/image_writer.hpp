// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 镜像写入 HAL (S10): 真机写 eMMC 分区; 开发用文件复制。
#ifndef OTA_AGENT__IMAGE_WRITER_HPP_
#define OTA_AGENT__IMAGE_WRITER_HPP_

#include <string>

#include "ota_agent/slot_manager.hpp"

namespace ota_agent {

class ImageWriter {
 public:
  virtual ~ImageWriter() = default;
  /// 将 image_path 写入指定槽; 成功返回 true。
  virtual bool write_slot(Slot slot, const std::string& image_path) = 0;
};

/// 把镜像复制到 <base>/<slot>.img (开发/测试)。
class FileImageWriter : public ImageWriter {
 public:
  explicit FileImageWriter(std::string base_dir) : base_dir_(std::move(base_dir)) {}
  bool write_slot(Slot slot, const std::string& image_path) override;
  std::string slot_path(Slot slot) const;

 private:
  std::string base_dir_;
};

}  // namespace ota_agent

#endif  // OTA_AGENT__IMAGE_WRITER_HPP_
