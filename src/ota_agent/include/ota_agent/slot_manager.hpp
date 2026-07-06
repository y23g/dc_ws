// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 双 bank 槽位管理 (S10.2): 升级失败自动回滚 (dual-bank)。
#ifndef OTA_AGENT__SLOT_MANAGER_HPP_
#define OTA_AGENT__SLOT_MANAGER_HPP_

#include <string>

namespace ota_agent {

enum class Slot { kA, kB };

const char* to_string(Slot s);

/// A/B 双槽: 升级写非活动槽, 启动确认后切换; 连续启动失败则回滚。
class SlotManager {
 public:
  explicit SlotManager(std::string state_path = "", int max_boot_attempts = 3);

  Slot active() const { return active_; }
  Slot inactive() const { return active_ == Slot::kA ? Slot::kB : Slot::kA; }
  bool update_pending() const { return pending_; }
  int boot_attempts() const { return boot_attempts_; }

  /// 标记开始升级 (目标=非活动槽)。
  void begin_update();

  /// 新槽每次启动尝试调用; 超过预算自动回滚, 返回 false。
  bool record_boot_attempt();

  /// 新槽启动成功, 提交切换。
  void confirm_boot();

  /// 放弃 pending, 留在原活动槽。
  void rollback();

  bool save() const;
  bool load();

 private:
  std::string state_path_;
  int max_boot_attempts_;
  Slot active_ = Slot::kA;
  bool pending_ = false;
  int boot_attempts_ = 0;
};

}  // namespace ota_agent

#endif  // OTA_AGENT__SLOT_MANAGER_HPP_
