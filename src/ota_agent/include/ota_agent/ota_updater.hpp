// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// OTA 升级编排 (S10): 验签 → 写非活动槽 → pending → confirm/rollback。
#ifndef OTA_AGENT__OTA_UPDATER_HPP_
#define OTA_AGENT__OTA_UPDATER_HPP_

#include <string>

#include "ota_agent/image_writer.hpp"
#include "ota_agent/manifest.hpp"
#include "ota_agent/slot_manager.hpp"

namespace ota_agent {

struct ApplyResult {
  bool ok = false;
  std::string error;
  Slot target = Slot::kB;
};

class OtaUpdater {
 public:
  OtaUpdater(std::string pub_pem, SlotManager* slots, ImageWriter* writer);

  /// 校验并写入非活动槽; 成功后进入 pending (待新槽启动确认)。
  ApplyResult apply(const OtaManifest& manifest, const std::string& image_path);

  void confirm() { slots_->confirm_boot(); }
  void rollback() { slots_->rollback(); }

 private:
  std::string pub_pem_;
  SlotManager* slots_;
  ImageWriter* writer_;
};

}  // namespace ota_agent

#endif  // OTA_AGENT__OTA_UPDATER_HPP_
