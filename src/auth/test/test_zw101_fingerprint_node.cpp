// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// zw101_fingerprint_node 单元测试
#include <gtest/gtest.h>
#include <rclcpp/rclcpp.hpp>

#include "auth/zw101_driver.hpp"
#include "auth/zw101_fingerprint_node.hpp"
#include "auth/operator_store.hpp"

using auth::OperatorStore;
using auth::Zw101Driver;
using auth::Zw101Driver::Status;
using auth::Zw101FingerprintNode;
using auth::srv::FingerprintEnrollRequest;
using auth::srv::FingerprintEnrollResponse;
using auth::srv::FingerprintDeleteRequest;
using auth::srv::FingerprintDeleteResponse;
using auth::srv::FingerprintSearchRequest;
using auth::srv::FingerprintSearchResponse;
using auth::srv::FingerprintGetInfoRequest;
using auth::srv::FingerprintGetInfoResponse;

namespace {
class StubDriverForNode : public Zw101Driver {
 public:
  bool open_called = false;
  bool open_return = true;
  bool write(std::unique_ptr<UartIo> /*uart*/, uint32_t /*addr*/) override {
    open_called = true;
    return open_return;
  }
  void close() override {}
  Status handshake() override { return handshake_status; }
  Status handshake_status = Status::OK;
  Status getImage() override { return get_image_status; }
  Status get_image_status = Status::OK;
  Status genChar(int = 1) override { return Status::OK; }
  Status regModel() override { return Status::OK; }
  Status storeChar(int = 1, int = 1) override { return store_status; }
  Status store_status = Status::OK;
  Status loadChar(int = 1, int = 1) override { return Status::OK; }
  Status search(int, int, int, int* matched, int* score) override {
    *matched = 1; *score = 87; return Status::OK;
  }
  Status deleteChar(int = 1, int = 1) override { return Status::OK; }
  int validTemplateNum() override { return 5; }
};
}  // namespace

TEST(Zw101FingerprintNode, EnrollUpdatesOperatorStore) {
  rclcpp::init(0, nullptr);
  auto stub = std::make_shared<StubDriverForNode>();
  OperatorStore store;
  auto node = std::make_shared<Zw101FingerprintNode>(stub.get(), &store,
      "/dev/ttyUSB0", 57600, 0xFFFFFFFF, 2, 5, 30, 50);
  auto req = std::make_shared<FingerprintEnrollRequest::Request>();
  req->operator_id = "alice";
  req->slot_id = 1;
  req->n_presses = 0;
  auto resp = std::make_shared<FingerprintEnrollResponse::Response>();
  node->onEnroll(req, resp);
  EXPECT_TRUE(resp->success);
  EXPECT_EQ(resp->slot_id, 1);
  EXPECT_EQ(resp->confirm_code, 0);
  auto op = store.by_id("alice");
  ASSERT_TRUE(op.has_value());
  EXPECT_EQ(op->fp_template_id, "1");
  rclcpp::shutdown();
}

TEST(Zw101FingerprintNode, EnrollGetImageFailReturnsError) {
  rclcpp::init(0, nullptr);
  auto stub = std::make_shared<StubDriverForNode>();
  stub->get_image_status = Status::NO_FINGER;
  OperatorStore store;
  auto node = std::make_shared<Zw101FingerprintNode>(stub.get(), &store,
      "/dev/ttyUSB0", 57600, 0xFFFFFFFF, 2, 5, 30, 50);
  auto req = std::make_shared<FingerprintEnrollRequest::Request>();
  req->operator_id = "bob";
  req->slot_id = 2;
  auto resp = std::make_shared<FingerprintEnrollResponse::Response>();
  node->onEnroll(req, resp);
  EXPECT_FALSE(resp->success);
  EXPECT_EQ(resp->confirm_code, 0x02);
  auto op = store.by_id("bob");
  EXPECT_FALSE(op.has_value());
  rclcpp::shutdown();
}

TEST(Zw101FingerprintNode, DeleteSucceedsAndRemovesOperator) {
  rclcpp::init(0, nullptr);
  auto stub = std::make_shared<StubDriverForNode>();
  OperatorStore store;
  // 预置 operator 在 slot 1
  Operator op; op.operator_id = "carol"; op.fp_template_id = "1";
  store.upsert(op);
  auto node = std::make_shared<Zw101FingerprintNode>(stub.get(), &store,
      "/dev/ttyUSB0", 57600, 0xFFFFFFFF, 2, 5, 30, 50);
  auto req = std::make_shared<FingerprintDeleteRequest::Request>();
  req->slot_id = 1; req->count = 1;
  auto resp = std::make_shared<FingerprintDeleteResponse::Response>();
  node->onDelete(req, resp);
  EXPECT_TRUE(resp->success);
  EXPECT_EQ(resp->deleted, 1);
  EXPECT_FALSE(store.by_id("carol").has_value());
  rclcpp::shutdown();
}

TEST(Zw101FingerprintNode, SearchFindsMatch) {
  rclcpp::init(0, nullptr);
  auto stub = std::make_shared<StubDriverForNode>();
  OperatorStore store;
  Operator op; op.operator_id = "dave"; op.fp_template_id = "1";
  store.upsert(op);
  auto node = std::make_shared<Zw101FingerprintNode>(stub.get(), &store,
      "/dev/ttyUSB0", 57600, 0xFFFFFFFF, 2, 5, 30, 50);
  auto req = std::make_shared<FingerprintSearchRequest::Request>();
  req->score_threshold = 50;
  auto resp = std::make_shared<FingerprintSearchResponse::Response>();
  node->onSearch(req, resp);
  EXPECT_TRUE(resp->matched);
  EXPECT_EQ(resp->slot_id, 1);
  EXPECT_EQ(resp->score, 87);
  EXPECT_EQ(resp->operator_id, "dave");
  rclcpp::shutdown();
}

TEST(Zw101FingerprintNode, GetInfoReportsValidTemplates) {
  rclcpp::init(0, nullptr);
  auto stub = std::make_shared<StubDriverForNode>();
  OperatorStore store;
  auto node = std::make_shared<Zw101FingerprintNode>(stub.get(), &store,
      "/dev/ttyUSB0", 57600, 0xFFFFFFFF, 2, 5, 30, 50);
  auto req = std::make_shared<FingerprintGetInfoRequest::Request>();
  auto resp = std::make_shared<FingerprintGetInfoResponse::Response>();
  node->onGetInfo(req, resp);
  EXPECT_EQ(resp->valid_template_num, 5);
  rclcpp::shutdown();
}
