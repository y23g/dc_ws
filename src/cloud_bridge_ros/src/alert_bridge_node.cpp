// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 告警桥接节点：订阅 /system_alert，level >= LEVEL_ERROR 上云
#include "cloud_bridge_ros/alert_bridge_node.hpp"

#include <memory>
#include <string>
#include <unordered_map>

#include "rclcpp/rclcpp.hpp"
#include "edge_agent_transport_http/http_mtls_transport.hpp"

namespace cloud_bridge_ros {

using edge_agent_msgs::msg::SystemAlert;
using edge_agent_core::AlertPayload;

namespace {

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

std::string severity_str(uint8_t level) {
  switch (level) {
    case SystemAlert::LEVEL_INFO: return "info";
    case SystemAlert::LEVEL_WARN: return "warn";
    case SystemAlert::LEVEL_ERROR: return "error";
    case SystemAlert::LEVEL_CRITICAL: return "critical";
    default: return "unknown";
  }
}

void try_declare(rclcpp::Node* n, const std::string& name, const std::string& def) {
  try { n->declare_parameter(name, def); }
  catch (const rclcpp::exceptions::ParameterAlreadyDeclaredException&) {}
}

}  // namespace

AlertBridgeNode::AlertBridgeNode(
    std::shared_ptr<edge_agent_core::Transport> transport,
    const rclcpp::NodeOptions& options)
    : Node("alert_bridge_node", options) {
  if (transport) {
    transport_ = std::move(transport);
  } else {
    try_declare(this, "jeecgboot_url", "https://192.168.1.50:8443");
    try_declare(this, "cert_path", "/var/lib/zing1/certs/device.crt");
    try_declare(this, "key_path", "/var/lib/zing1/certs/device.key");
    try_declare(this, "jwt_cache_path", "/var/lib/zing1/jwt_cache.json");
    std::string base_url = get_parameter("jeecgboot_url").as_string();
    auto http = std::make_shared<edge_agent_transport_http::HttpMtlsTransport>(base_url);
    http->set_cert_paths(
        get_parameter("cert_path").as_string(),
        get_parameter("key_path").as_string());
    http->set_jwt_cache_path(
        get_parameter("jwt_cache_path").as_string());
    transport_ = http;
  }

  sub_ = create_subscription<SystemAlert>(
      "/system_alert", 10,
      [this](const SystemAlert::SharedPtr msg) { on_alert(msg); });

  RCLCPP_INFO(get_logger(), "alert_bridge_node 启动 (告警级别阈值=ERROR)");
}

void AlertBridgeNode::on_alert(const SystemAlert::SharedPtr msg) {
  if (msg->level < SystemAlert::LEVEL_ERROR) {
    return;  // INFO / WARN 不上云（仅本地日志）
  }
  if (!transport_) {
    RCLCPP_WARN(get_logger(), "告警 %s 被丢弃：transport 未就绪",
                msg->message.c_str());
    return;
  }

  AlertPayload a;
  auto it = kReasonMap.find(msg->reason);
  a.alert_type = (it != kReasonMap.end()) ? it->second : "unknown";
  a.severity = severity_str(msg->level);
  a.message = msg->message;
  a.ts_ns = msg->ts;

  bool ok = transport_->post_alert(a);
  if (ok) {
    RCLCPP_INFO(get_logger(), "alert 上云 OK: severity=%s type=%s msg=%s",
                a.severity.c_str(), a.alert_type.c_str(), a.message.c_str());
  } else {
    RCLCPP_ERROR(get_logger(), "alert 上云 FAIL: msg=%s", a.message.c_str());
  }
}

}  // namespace cloud_bridge_ros