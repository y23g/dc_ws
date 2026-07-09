// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "cloud_bridge_ros/alert_bridge_node.hpp"

#include <memory>
#include <string>
#include <unordered_map>

namespace cloud_bridge_ros {
namespace {

using edge_agent_msgs::msg::SystemAlert;

const std::unordered_map<uint8_t, std::string> kReasonMap = {
    {SystemAlert::REASON_HEARTBEAT_TIMEOUT, "heartbeat_timeout"},
    {SystemAlert::REASON_USB_DISCONNECT, "usb_disconnect"},
    {SystemAlert::REASON_BATTERY_SWAP, "battery_swap"},
    {SystemAlert::REASON_BATTERY_LOW, "battery_low"},
    {SystemAlert::REASON_SENSOR_FAIL, "sensor_fail"},
    {SystemAlert::REASON_STORAGE_FULL, "storage_full"},
    {SystemAlert::REASON_CLOCK_DRIFT, "clock_drift"},
    {SystemAlert::REASON_SD_EJECT, "sd_eject"},
    {SystemAlert::REASON_DEVICE_DISCONNECT, "device_disconnect"},
    {SystemAlert::REASON_SELFTEST_FAIL, "selftest_fail"},
};

std::string SeverityString(uint8_t level) {
  switch (level) {
    case SystemAlert::LEVEL_INFO: return "INFO";
    case SystemAlert::LEVEL_WARN: return "WARN";
    case SystemAlert::LEVEL_ERROR: return "ERROR";
    case SystemAlert::LEVEL_CRITICAL: return "CRITICAL";
    default: return "UNKNOWN";
  }
}

}  // namespace

AlertBridgeNode::AlertBridgeNode(
    std::shared_ptr<edge_agent_core::Transport> transport,
    const rclcpp::NodeOptions& options)
    : Node("alert_bridge_node", options) {
  config_ = LoadCloudBridgeConfig(this);
  transport_ = transport ? std::move(transport) : CreateHttpTransport(config_);
  sub_ = create_subscription<SystemAlert>(
      "/system_alert", 10,
      [this](const SystemAlert::SharedPtr msg) { OnAlert(msg); });
  RCLCPP_INFO(get_logger(), "alert_bridge_node ready: topic=/system_alert");
}

void AlertBridgeNode::OnAlert(const SystemAlert::SharedPtr msg) {
  if (msg->level < SystemAlert::LEVEL_ERROR) return;
  edge_agent_core::AlertPayload payload;
  auto it = kReasonMap.find(msg->reason);
  payload.alert_type = it == kReasonMap.end() ? "unknown" : it->second;
  payload.severity = SeverityString(msg->level);
  payload.message = msg->message;
  payload.ts_ns = msg->ts;
  payload.context["device_sn"] = config_.device_sn;
  payload.context["device_id"] = msg->device_id;
  if (transport_ && transport_->post_alert(payload)) {
    RCLCPP_INFO(get_logger(), "cloud alert OK: %s", payload.alert_type.c_str());
  } else {
    RCLCPP_WARN(get_logger(), "cloud alert FAIL: %s",
                payload.alert_type.c_str());
  }
}

}  // namespace cloud_bridge_ros
