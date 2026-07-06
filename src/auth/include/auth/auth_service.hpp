// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 认证服务 (A02 / IF-03): 指纹主流程 + 工牌 + 5 键备选, 3 次失败锁定。
#ifndef AUTH__AUTH_SERVICE_HPP_
#define AUTH__AUTH_SERVICE_HPP_

#include <cstdint>
#include <string>

#include "auth/audit_log.hpp"
#include "auth/operator_store.hpp"

namespace auth {

struct AuthResult {
  bool success = false;
  bool locked = false;
  std::string operator_id;
  std::string name;
  std::string role;
  std::string detail;
};

class AuthService {
 public:
  /// store/audit 不持有所有权; audit 可为 nullptr。
  explicit AuthService(OperatorStore* store, AuditLog* audit = nullptr,
                       int max_failures = 3);

  AuthResult auth_fingerprint(const std::string& fp_template_id, uint64_t ts_ns = 0);
  AuthResult auth_badge(const std::string& badge_id, uint64_t ts_ns = 0);
  AuthResult auth_keypad(size_t index, uint64_t ts_ns = 0);

  bool locked() const { return locked_; }
  int consecutive_failures() const { return failures_; }
  /// 超时(120s)后由调用方解锁。
  void reset_lock();

 private:
  AuthResult finish(const std::optional<Operator>& op, const char* method,
                    uint64_t ts_ns);

  OperatorStore* store_;
  AuditLog* audit_;
  int max_failures_;
  int failures_ = 0;
  bool locked_ = false;
};

}  // namespace auth

#endif  // AUTH__AUTH_SERVICE_HPP_
