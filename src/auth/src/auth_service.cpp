// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "auth/auth_service.hpp"

namespace auth {

AuthService::AuthService(OperatorStore* store, AuditLog* audit, int max_failures)
    : store_(store), audit_(audit), max_failures_(max_failures) {}

AuthResult AuthService::finish(const std::optional<Operator>& op,
                               const char* method, uint64_t ts_ns) {
  AuthResult r;
  if (op.has_value()) {
    failures_ = 0;
    r.success = true;
    r.operator_id = op->operator_id;
    r.name = op->name;
    r.role = op->role;
  } else {
    ++failures_;
    if (failures_ >= max_failures_) locked_ = true;
    r.detail = "未匹配到操作员";
  }
  r.locked = locked_;
  if (audit_) {
    audit_->record({ts_ns, r.operator_id, method, r.success});
  }
  return r;
}

AuthResult AuthService::auth_fingerprint(const std::string& fp_template_id,
                                         uint64_t ts_ns) {
  if (locked_) return {false, true, "", "", "", "已锁定"};
  return finish(store_->by_fp(fp_template_id), "fingerprint", ts_ns);
}

AuthResult AuthService::auth_badge(const std::string& badge_id, uint64_t ts_ns) {
  if (locked_) return {false, true, "", "", "", "已锁定"};
  return finish(store_->by_badge(badge_id), "badge", ts_ns);
}

AuthResult AuthService::auth_keypad(size_t index, uint64_t ts_ns) {
  if (locked_) return {false, true, "", "", "", "已锁定"};
  const auto list = store_->list_sorted_by_name();
  std::optional<Operator> op;
  if (index < list.size()) op = list[index];
  return finish(op, "keypad", ts_ns);
}

void AuthService::reset_lock() {
  locked_ = false;
  failures_ = 0;
}

}  // namespace auth
