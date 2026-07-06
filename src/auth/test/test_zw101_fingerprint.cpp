// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// Zw101Fingerprint 单元测试
#include <gtest/gtest.h>

#include "auth/zw101_driver.hpp"
#include "auth/zw101_fingerprint.hpp"

using auth::FingerprintSensor;
using auth::Zw101Driver;
using auth::Zw101Driver::Status;
using auth::Zw101Fingerprint;

namespace {
class StubDriver : public Zw101Driver {
 public:
  Status next_status = Status::OK;
  int get_image_calls = 0;
  Status getImage() override {
    ++get_image_calls;
    return next_status;
  }
  int last_buffer_id = -1;
  Status genChar(int buffer_id = 1) override {
    last_buffer_id = buffer_id;
    return next_status;
  }
  std::string model() const override { return "stub"; }
};
}  // namespace

TEST(Zw101Fingerprint, CaptureSucceedsReturnsBufferId) {
  StubDriver stub;
  stub.next_status = Status::OK;
  Zw101Fingerprint fp(&stub);
  EXPECT_EQ(fp.capture(), "1");
  EXPECT_EQ(stub.get_image_calls, 1);
  EXPECT_EQ(stub.last_buffer_id, 1);
}

TEST(Zw101Fingerprint, CaptureFailsWhenGetImageNoFinger) {
  StubDriver stub;
  stub.next_status = Status::NO_FINGER;
  Zw101Fingerprint fp(&stub);
  EXPECT_EQ(fp.capture(), "");
}

TEST(Zw101Fingerprint, ModelReturnsZw101) {
  StubDriver stub;
  Zw101Fingerprint fp(&stub);
  EXPECT_EQ(fp.model(), "zw101");
}
