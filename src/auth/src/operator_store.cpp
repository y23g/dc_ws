// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "auth/operator_store.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace auth {

void OperatorStore::upsert(const Operator& op) { ops_[op.operator_id] = op; }

bool OperatorStore::remove(const std::string& operator_id) {
  return ops_.erase(operator_id) > 0;
}

std::optional<Operator> OperatorStore::by_id(
    const std::string& operator_id) const {
  auto it = ops_.find(operator_id);
  if (it == ops_.end()) return std::nullopt;
  return it->second;
}

std::optional<Operator> OperatorStore::by_fp(
    const std::string& fp_template_id) const {
  if (fp_template_id.empty()) return std::nullopt;
  for (const auto& kv : ops_) {
    if (kv.second.fp_template_id == fp_template_id) return kv.second;
  }
  return std::nullopt;
}

std::optional<Operator> OperatorStore::by_badge(
    const std::string& badge_id) const {
  if (badge_id.empty()) return std::nullopt;
  for (const auto& kv : ops_) {
    if (kv.second.badge_id == badge_id) return kv.second;
  }
  return std::nullopt;
}

std::vector<Operator> OperatorStore::list_sorted_by_name() const {
  std::vector<Operator> out;
  out.reserve(ops_.size());
  for (const auto& kv : ops_) out.push_back(kv.second);
  std::sort(out.begin(), out.end(), [](const Operator& a, const Operator& b) {
    if (a.name != b.name) return a.name < b.name;
    return a.operator_id < b.operator_id;  // 稳定 tie-break
  });
  return out;
}

bool OperatorStore::save_csv(const std::string& path) const {
  std::ofstream f(path, std::ios::trunc);
  if (!f) return false;
  // 用 TAB 分隔, 规避姓名中的逗号。
  for (const auto& op : list_sorted_by_name()) {
    f << op.operator_id << '\t' << op.name << '\t' << op.role << '\t'
      << op.fp_template_id << '\t' << op.badge_id << '\n';
  }
  return static_cast<bool>(f);
}

bool OperatorStore::load_csv(const std::string& path) {
  std::ifstream f(path);
  if (!f) return false;
  ops_.clear();
  std::string line;
  while (std::getline(f, line)) {
    std::istringstream iss(line);
    Operator op;
    std::getline(iss, op.operator_id, '\t');
    std::getline(iss, op.name, '\t');
    std::getline(iss, op.role, '\t');
    std::getline(iss, op.fp_template_id, '\t');
    std::getline(iss, op.badge_id, '\t');
    if (!op.operator_id.empty()) ops_[op.operator_id] = op;
  }
  return true;
}

}  // namespace auth
