// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include <set>
#include <string>

#include "edge_agent_core/uuid.hpp"

using edge_agent_core::generate_uuid4;

TEST(Uuid, FormatIsRfc4122V4) {
  const std::string u = generate_uuid4();
  ASSERT_EQ(u.size(), 36u);
  EXPECT_EQ(u[8], '-');
  EXPECT_EQ(u[13], '-');
  EXPECT_EQ(u[18], '-');
  EXPECT_EQ(u[23], '-');
  EXPECT_EQ(u[14], '4');                       // version 4
  EXPECT_TRUE(u[19] == '8' || u[19] == '9' ||  // variant 10xx
              u[19] == 'a' || u[19] == 'b');
}

TEST(Uuid, Unique) {
  std::set<std::string> seen;
  for (int i = 0; i < 5000; ++i) {
    EXPECT_TRUE(seen.insert(generate_uuid4()).second);
  }
}
