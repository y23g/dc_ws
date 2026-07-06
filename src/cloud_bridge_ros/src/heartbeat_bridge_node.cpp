// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 心跳桥接节点：订阅 /device_status，每 30s 调一次 transport->heartbeat()
#include "cloud_bridge_ros/heartbeat_bridge_node.hpp"

#include <chrono>
#include <memory>
#include <string>

#include "rclcpp/rclcpp.hpp"
#include "edge_agent_transport_http/http_mtls_transport.hpp"

namespace cloud_bridge_ros {

using namespace std::chrono_literals;

// try declare, 捕获重复声明异常 (launch 文件可能先 declare 了)
static void try_declare(rclcpp::Node* n, const std::string& name, const std::string& def) {
  try {
    n->declare_parameter(name, def);
  } catch (const rclcpp::exceptions::ParameterAlreadyDeclaredException&) {
    // 已经 declare 过 (来自 launch 文件), 忽略
  }
}

HeartbeatBridgeNode::HeartbeatBridgeNode(
    std::shared_ptr<edge_agent_core::Transport> transport,
    const rclcpp::NodeOptions& options)
    : Node("heartbeat_bridge_node", options) {
  // 如果有外部 transport 注入就用 (向后兼容); 否则从 ROS 参数构造
  if (transport) {
    transport_ = std::move(transport);
    RCLCPP_INFO(get_logger(), "使用外部 transport 注入");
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
    RCLCPP_INFO(get_logger(), "已构造 HttpMtlsTransport 实例, jeecgboot_url=%s",
                base_url.c_str());
  }

  // 订阅设备状态
  sub_ = create_subscription<edge_agent_msgs::msg::DeviceStatus>(
      "/device_status", 10,
      [this](const edge_agent_msgs::msg::DeviceStatus::SharedPtr msg) {
        on_status(msg);
      });

  // 30s 心跳定时器
  timer_ = create_wall_timer(
      30s,
      [this]() {
        if (transport_) {
          bool ok = transport_->heartbeat(last_payload_);
          RCLCPP_DEBUG(get_logger(),
                       "heartbeat %s", ok ? "OK" : "FAIL");
        }
      });

  RCLCPP_INFO(get_logger(), "heartbeat_bridge_node 启动 (30s 周期)");
}

void HeartbeatBridgeNode::on_status(
    const edge_agent_msgs::msg::DeviceStatus::SharedPtr msg) {
  last_payload_.battery_pct = msg->battery_pct;
  last_payload_.storage_free_gb = msg->storage_free_gb;
  last_payload_.cpu_pct = msg->cpu_pct;
  last_payload_.mem_pct = msg->mem_pct;
  last_payload_.ts_ns = msg->ts;
  last_payload_.sensor_status.clear();
  last_payload_.sensor_status["device_id"] = msg->device_id;
  last_payload_.sensor_status["signal_quality"] =
      std::to_string(msg->signal_quality);
}

}  // namespace cloud_bridge_ros
