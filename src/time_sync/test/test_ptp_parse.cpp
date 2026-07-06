// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include <cstdint>

#include "time_sync/ptp_clock_source.hpp"

using time_sync::PtpClockSource;

TEST(PtpParse, ExtractsMasterOffset) {
  const std::string out =
      "sending: GET TIME_STATUS_NP\n"
      "\t001b19.fffe.000000-0 seq 0 RESPONSE MANAGEMENT TIME_STATUS_NP\n"
      "\t\tmaster_offset              -1234\n"
      "\t\tingress_time               1600000000000000000\n";
  int64_t off = 0;
  ASSERT_TRUE(PtpClockSource::parse_offset(out, &off));
  EXPECT_EQ(off, -1234);
}

TEST(PtpParse, FailsWhenAbsent) {
  int64_t off = 0;
  EXPECT_FALSE(PtpClockSource::parse_offset("no relevant fields here", &off));
}
