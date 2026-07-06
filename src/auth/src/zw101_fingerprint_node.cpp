// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "auth/zw101_fingerprint_node.hpp"

#include <std_msgs/msg/string.hpp>

#include <utility>

namespace auth {

void Zw101FingerprintNode::publishState(const std::string& s) {
  std_msgs::msg::String msg;
  msg.data = s;
  state_pub_->publish(msg);
}

void Zw101FingerprintNode::publishEvent(const std::string& kind,
                                       const std::string& detail) {
  std_msgs::msg::String msg;
  msg.data = "{\"kind\":\"" + kind + "\",\"detail\":\"" + detail + "\"}";
  event_pub_->publish(msg);
}

Zw101FingerprintNode::Zw101FingerprintNode(
    Zw101Driver* drv, OperatorStore* store, const std::string& device,
    int baud, uint32_t addr, int n_enroll_default, int finger_timeout_sec,
    int enroll_wait_sec, int search_score_threshold)
    : Node("zw101_fingerprint_node"),
      drv_(drv), store_(store),
      n_enroll_default_(n_enroll_default),
      finger_timeout_sec_(finger_timeout_sec),
      enroll_wait_sec_(enroll_wait_sec),
      search_score_threshold_(search_score_threshold) {
  // 打开串口
  auto uart = open_serial(device, baud);
  if (!uart || !drv_->open(std::move(uart), addr)) {
    RCLCPP_ERROR(get_logger(),
                 "Failed to open ZW101 on " + device + " (continuing; service calls will return error)");
  }
  state_pub_ = create_publisher<std_msgs::msg::String>("/fingerprint/state", 10);
  event_pub_ = create_publisher<std_msgs::msg::String>("/fingerprint/event", 10);
  enroll_srv_ = create_service<srv::FingerprintEnroll>(
      "enroll_fingerprint",
      std::bind(&Zw101FingerprintNode::onEnroll, this,
                std::placeholders::_1, std::placeholders::_2));
  delete_srv_ = create_service<srv::FingerprintDelete>(
      "delete_fingerprint",
      std::bind(&Zw101FingerprintNode::onDelete, this,
                std::placeholders::_1, std::placeholders::_2));
  search_srv_ = create_service<srv::FingerprintSearch>(
      "search_fingerprint",
      std::bind(&Zw101FingerprintNode::onSearch, this,
                std::placeholders::_1, std::placeholders::_2));
  info_srv_ = create_service<srv::FingerprintGetInfo>(
      "get_fingerprint_info",
      std::bind(&Zw101FingerprintNode::onGetInfo, this,
                std::placeholders::_1, std::placeholders::_2));
  publishState("idle");
}

void Zw101FingerprintNode::onEnroll(
    const srv::FingerprintEnrollRequest::SharedPtr req,
    srv::FingerprintEnrollResponse::SharedPtr resp) {
  resp->slot_id = req->slot_id;
  int n = req->n_presses > 0 ? req->n_presses : n_enroll_default_;
  publishState("awaiting_finger");
  for (int i = 0; i < n; ++i) {
    auto st = drv_->getImage();
    if (st != Zw101Driver::Status::OK) {
      publishState("error");
      resp->success = false;
      resp->confirm_code = static_cast<int>(st);
      resp->detail = (i == 0) ? "no_finger" : "image_fail";
      return;
    }
    st = drv_->genChar(1);
    if (st != Zw101Driver::Status::OK) {
      publishState("error");
      resp->success = false;
      resp->confirm_code = static_cast<int>(st);
      resp->detail = "genchar_fail";
      return;
    }
    publishState("reading");
  }
  auto st = drv_->regModel();
  if (st != Zw101Driver::Status::OK) {
    publishState("error");
    resp->success = false;
    resp->confirm_code = static_cast<int>(st);
    resp->detail = "regmodel_fail";
    return;
  }
  st = drv_->storeChar(1, req->slot_id);
  if (st != Zw101Driver::Status::OK) {
    publishState("error");
    resp->success = false;
    resp->confirm_code = static_cast<int>(st);
    resp->detail = "store_fail";
    return;
  }
  // 同步到 OperatorStore
  Operator op;
  op.operator_id = req->operator_id;
  op.name = req->name;
  op.role = req->role;
  op.fp_template_id = std::to_string(req->slot_id);
  store_->upsert(op);
  publishState("enrolled");
  publishEvent("enrolled", "slot=" + std::to_string(req->slot_id));
  resp->success = true;
  resp->confirm_code = 0;
  resp->detail = "ok";
}

void Zw101FingerprintNode::onDelete(
    const srv::FingerprintDeleteRequest::SharedPtr req,
    srv::FingerprintDeleteResponse::SharedPtr resp) {
  auto st = drv_->deleteChar(req->slot_id, req->count);
  publishState("deleted");
  resp->success = (st == Zw101Driver::Status::OK);
  resp->deleted = resp->success ? req->count : 0;
  resp->confirm_code = static_cast<int>(st);
  resp->detail = resp->success ? "ok" : "fail";
  if (resp->success) {
    const std::string slot_str = std::to_string(req->slot_id);
    for (const auto& op : store_->list_sorted_by_name()) {
      if (op.fp_template_id == slot_str) {
        store_->remove(op.operator_id);
        break;
      }
    }
    publishEvent("deleted", "slot=" + slot_str);
  }
}

void Zw101FingerprintNode::onSearch(
    const srv::FingerprintSearchRequest::SharedPtr req,
    srv::FingerprintSearchResponse::SharedPtr resp) {
  publishState("searching");
  int matched_page = -1, score = 0;
  auto st1 = drv_->getImage();
  if (st1 != Zw101Driver::Status::OK) {
    publishState("error");
    resp->matched = false;
    resp->confirm_code = static_cast<int>(st1);
    resp->detail = "get_image_fail";
    return;
  }
  auto st2 = drv_->genChar(2);
  if (st2 != Zw101Driver::Status::OK) {
    publishState("error");
    resp->matched = false;
    resp->confirm_code = static_cast<int>(st2);
    resp->detail = "genchar_fail";
    return;
  }
  auto st = drv_->search(2, 0, 50, &matched_page, &score);
  if (st == Zw101Driver::Status::OK && score >= req->score_threshold) {
    publishState("search_ok");
    publishEvent("search_ok", "slot=" + std::to_string(matched_page) +
                                  ",score=" + std::to_string(score));
    resp->matched = true;
    resp->slot_id = matched_page;
    resp->score = score;
    resp->confirm_code = 0;
    auto op = store_->by_fp(std::to_string(matched_page));
    resp->operator_id = op.has_value() ? op->operator_id : "";
    resp->detail = "ok";
  } else {
    publishState("error");
    resp->matched = false;
    resp->confirm_code = static_cast<int>(st);
    resp->detail = "no_match";
  }
}

void Zw101FingerprintNode::onGetInfo(
    const srv::FingerprintGetInfoRequest::SharedPtr /*req*/,
    srv::FingerprintGetInfoResponse::SharedPtr resp) {
  int n = drv_->validTemplateNum();
  resp->valid_template_num = n;
  resp->total_capacity = 50;  // 默认 M 系列容量
  resp->used = n;
  resp->baud_setting = 6;     // N=6 → 57600 baud
  resp->confirm_code = 0;
  resp->detail = "ok";
}

}  // namespace auth
