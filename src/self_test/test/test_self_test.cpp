// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include <vector>

#include "self_test/self_test.hpp"

using namespace self_test;

namespace {
CheckItem pass_item(const std::string& name, Category c, Severity s) {
  return {name, c, s, [] { return CheckResult::ok("ok"); }};
}
CheckItem fail_item(const std::string& name, Category c, Severity s) {
  return {name, c, s, [] { return CheckResult::fail("boom"); }};
}
}  // namespace

TEST(SelfTest, AllPass) {
  SelfTest t;
  t.add(pass_item("a", Category::kHardware, Severity::kCritical));
  t.add(pass_item("b", Category::kService, Severity::kWarning));
  auto r = t.run();
  EXPECT_TRUE(r.all_passed());
  EXPECT_FALSE(r.has_critical_failure());
  EXPECT_EQ(r.passed_count(), 2u);
  EXPECT_EQ(r.failed_count(), 0u);
}

TEST(SelfTest, CriticalFailureDetected) {
  SelfTest t;
  t.add(pass_item("a", Category::kHardware, Severity::kCritical));
  t.add(fail_item("b", Category::kDriver, Severity::kCritical));
  auto r = t.run();
  EXPECT_FALSE(r.all_passed());
  EXPECT_TRUE(r.has_critical_failure());
  EXPECT_EQ(r.failed_count(), 1u);
}

TEST(SelfTest, WarningFailureNotCritical) {
  SelfTest t;
  t.add(fail_item("w", Category::kService, Severity::kWarning));
  auto r = t.run();
  EXPECT_FALSE(r.all_passed());
  EXPECT_FALSE(r.has_critical_failure());  // 仅警告, 不阻断会话
}

TEST(SelfTest, RunsInPhaseOrder) {
  SelfTest t;
  t.add(pass_item("svc", Category::kService, Severity::kWarning));
  t.add(pass_item("hw", Category::kHardware, Severity::kCritical));
  t.add(pass_item("drv", Category::kDriver, Severity::kWarning));
  auto r = t.run();
  ASSERT_EQ(r.items.size(), 3u);
  EXPECT_EQ(r.items[0].category, Category::kHardware);
  EXPECT_EQ(r.items[1].category, Category::kDriver);
  EXPECT_EQ(r.items[2].category, Category::kService);
}

TEST(SelfTest, BuiltinChecks) {
  EXPECT_TRUE(check_path_exists("/tmp")().passed);
  EXPECT_FALSE(check_path_exists("/no/such/path/xyz")().passed);
  EXPECT_TRUE(check_min_free_gb("/tmp", 0.0)().passed);
  EXPECT_FALSE(check_min_free_gb("/tmp", 1e9)().passed);  // 不可能有 1EB
  EXPECT_TRUE(check_writable("/tmp")().passed);
}

TEST(SelfTest, EmptyFnFails) {
  SelfTest t;
  t.add({"noop", Category::kHardware, Severity::kWarning, nullptr});
  auto r = t.run();
  EXPECT_FALSE(r.items[0].result.passed);
}
