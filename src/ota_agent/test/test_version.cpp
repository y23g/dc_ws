// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include "ota_agent/version.hpp"

using ota_agent::Version;

TEST(Version, ParsesValid) {
  Version v;
  ASSERT_TRUE(Version::parse("2.0.1", &v));
  EXPECT_EQ(v.major, 2);
  EXPECT_EQ(v.minor, 0);
  EXPECT_EQ(v.patch, 1);
  EXPECT_EQ(v.str(), "2.0.1");
}

TEST(Version, ParsesWithVPrefix) {
  Version v;
  ASSERT_TRUE(Version::parse("v1.4.10", &v));
  EXPECT_EQ(v.minor, 4);
  EXPECT_EQ(v.patch, 10);
}

TEST(Version, RejectsMalformed) {
  Version v;
  EXPECT_FALSE(Version::parse("1.2", &v));
  EXPECT_FALSE(Version::parse("abc", &v));
  EXPECT_FALSE(Version::parse("", &v));
}

TEST(Version, Comparison) {
  Version a, b;
  Version::parse("1.2.3", &a);
  Version::parse("1.3.0", &b);
  EXPECT_TRUE(a < b);
  EXPECT_TRUE(b.is_newer_than(a));
  EXPECT_FALSE(a.is_newer_than(b));

  Version c;
  Version::parse("1.2.3", &c);
  EXPECT_TRUE(a == c);
}
