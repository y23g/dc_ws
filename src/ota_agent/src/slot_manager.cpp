// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "ota_agent/slot_manager.hpp"

#include <fstream>
#include <sstream>
#include <utility>

namespace ota_agent {

const char* to_string(Slot s) { return s == Slot::kA ? "A" : "B"; }

SlotManager::SlotManager(std::string state_path, int max_boot_attempts)
    : state_path_(std::move(state_path)), max_boot_attempts_(max_boot_attempts) {}

void SlotManager::begin_update() {
  pending_ = true;
  boot_attempts_ = 0;
  if (!state_path_.empty()) save();
}

bool SlotManager::record_boot_attempt() {
  if (!pending_) return true;
  ++boot_attempts_;
  if (boot_attempts_ > max_boot_attempts_) {
    rollback();
    return false;
  }
  if (!state_path_.empty()) save();
  return true;
}

void SlotManager::confirm_boot() {
  if (!pending_) return;
  active_ = inactive();  // 切到新槽
  pending_ = false;
  boot_attempts_ = 0;
  if (!state_path_.empty()) save();
}

void SlotManager::rollback() {
  pending_ = false;
  boot_attempts_ = 0;
  if (!state_path_.empty()) save();
}

bool SlotManager::save() const {
  std::ofstream f(state_path_, std::ios::trunc);
  if (!f) return false;
  f << "active " << (active_ == Slot::kA ? "A" : "B") << '\n';
  f << "pending " << (pending_ ? 1 : 0) << '\n';
  f << "attempts " << boot_attempts_ << '\n';
  return static_cast<bool>(f);
}

bool SlotManager::load() {
  std::ifstream f(state_path_);
  if (!f) return false;
  std::string key;
  while (f >> key) {
    if (key == "active") {
      std::string v;
      f >> v;
      active_ = (v == "B") ? Slot::kB : Slot::kA;
    } else if (key == "pending") {
      int v = 0;
      f >> v;
      pending_ = (v != 0);
    } else if (key == "attempts") {
      f >> boot_attempts_;
    }
  }
  return true;
}

}  // namespace ota_agent
