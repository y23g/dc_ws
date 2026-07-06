// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include "auth/audit_log.hpp"
#include "auth/auth_service.hpp"
#include "auth/operator_store.hpp"

using namespace auth;

namespace {
OperatorStore make_store() {
  OperatorStore s;
  Operator a;
  a.operator_id = "EMP-001";
  a.name = "Alice";
  a.role = "operator";
  a.fp_template_id = "FP1";
  a.badge_id = "BADGE1";
  s.upsert(a);
  return s;
}
}  // namespace

TEST(AuthService, FingerprintSuccess) {
  auto store = make_store();
  AuthService svc(&store);
  const auto r = svc.auth_fingerprint("FP1");
  EXPECT_TRUE(r.success);
  EXPECT_EQ(r.operator_id, "EMP-001");
  EXPECT_EQ(r.role, "operator");
  EXPECT_EQ(svc.consecutive_failures(), 0);
}

TEST(AuthService, BadgeSuccess) {
  auto store = make_store();
  AuthService svc(&store);
  EXPECT_TRUE(svc.auth_badge("BADGE1").success);
}

TEST(AuthService, KeypadByIndex) {
  auto store = make_store();
  AuthService svc(&store);
  const auto r = svc.auth_keypad(0);  // 排序后第 0 个 = Alice
  EXPECT_TRUE(r.success);
  EXPECT_EQ(r.operator_id, "EMP-001");
  EXPECT_FALSE(svc.auth_keypad(99).success);  // 越界
}

TEST(AuthService, LocksAfterThreeFailures) {
  auto store = make_store();
  AuthService svc(&store, nullptr, /*max_failures=*/3);
  EXPECT_FALSE(svc.auth_fingerprint("WRONG").success);
  EXPECT_FALSE(svc.auth_fingerprint("WRONG").success);
  auto r3 = svc.auth_fingerprint("WRONG");
  EXPECT_FALSE(r3.success);
  EXPECT_TRUE(r3.locked);
  EXPECT_TRUE(svc.locked());

  // 锁定后即便正确指纹也拒绝。
  auto r4 = svc.auth_fingerprint("FP1");
  EXPECT_FALSE(r4.success);
  EXPECT_TRUE(r4.locked);
}

TEST(AuthService, ResetUnlocks) {
  auto store = make_store();
  AuthService svc(&store, nullptr, 1);
  svc.auth_fingerprint("WRONG");
  ASSERT_TRUE(svc.locked());
  svc.reset_lock();
  EXPECT_FALSE(svc.locked());
  EXPECT_TRUE(svc.auth_fingerprint("FP1").success);
}

TEST(AuthService, SuccessResetsFailureCount) {
  auto store = make_store();
  AuthService svc(&store, nullptr, 3);
  svc.auth_fingerprint("WRONG");
  EXPECT_EQ(svc.consecutive_failures(), 1);
  svc.auth_fingerprint("FP1");  // 成功
  EXPECT_EQ(svc.consecutive_failures(), 0);
}

TEST(AuthService, AuditRecorded) {
  auto store = make_store();
  AuditLog audit;
  AuthService svc(&store, &audit);
  svc.auth_fingerprint("FP1", 100);
  svc.auth_fingerprint("WRONG", 200);
  ASSERT_EQ(audit.size(), 2u);
  EXPECT_TRUE(audit.entries()[0].success);
  EXPECT_EQ(audit.entries()[0].operator_id, "EMP-001");
  EXPECT_FALSE(audit.entries()[1].success);
  EXPECT_EQ(audit.entries()[1].method, "fingerprint");
}
