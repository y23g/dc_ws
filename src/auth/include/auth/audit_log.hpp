// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 认证审计日志 (A02): 不可删除审计 (生产写 PostgreSQL append-only)。
#ifndef AUTH__AUDIT_LOG_HPP_
#define AUTH__AUDIT_LOG_HPP_

#include <cstdint>
#include <string>
#include <vector>

namespace auth {

struct AuditEntry {
  uint64_t ts_ns = 0;
  std::string operator_id;  ///< 失败时可为空
  std::string method;       ///< fingerprint | badge | keypad
  bool success = false;
};

class AuditLog {
 public:
  void record(const AuditEntry& e) { entries_.push_back(e); }
  const std::vector<AuditEntry>& entries() const { return entries_; }
  size_t size() const { return entries_.size(); }

  /// 追加写文件 (append-only)。
  bool append_to(const std::string& path) const;

 private:
  std::vector<AuditEntry> entries_;
};

}  // namespace auth

#endif  // AUTH__AUDIT_LOG_HPP_
