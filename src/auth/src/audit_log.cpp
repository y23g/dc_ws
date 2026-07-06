// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "auth/audit_log.hpp"

#include <fstream>

namespace auth {

bool AuditLog::append_to(const std::string& path) const {
  std::ofstream f(path, std::ios::app);
  if (!f) return false;
  for (const auto& e : entries_) {
    f << e.ts_ns << '\t' << e.operator_id << '\t' << e.method << '\t'
      << (e.success ? "OK" : "FAIL") << '\n';
  }
  return static_cast<bool>(f);
}

}  // namespace auth
