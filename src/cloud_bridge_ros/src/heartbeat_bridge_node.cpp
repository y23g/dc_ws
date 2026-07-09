// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "cloud_bridge_ros/heartbeat_bridge_node.hpp"

#include <chrono>
#include <memory>
#include <sstream>
#include <string>

namespace cloud_bridge_ros {
namespace {

bool IsSpaceBoxDevice(const std::string& device_id,
                      const std::string& configured_sn) {
  return device_id.empty() || device_id == configured_sn ||
         device_id == "SPACE" || device_id == "SPACE_BOX";
}

std::string BoolString(bool value) {
  return value ? "true" : "false";
}

}  // namespace

HeartbeatBridgeNode::HeartbeatBridgeNode(
    std::shared_ptr<edge_agent_core::Transport> transport,
    const rclcpp::NodeOptions& options)
    : Node("heartbeat_bridge_node", options) {
  config_ = LoadCloudBridgeConfig(this);
  transport_ = transport ? std::move(transport) : CreateHttpTransport(config_);
  last_payload_.sensor_status["device_sn"] = config_.device_sn;
  last_payload_.sensor_status["status"] = "UNKNOWN";

  sub_ = create_subscription<edge_agent_msgs::msg::DeviceStatus>(
      "/device/status", 10,
      [this](const edge_agent_msgs::msg::DeviceStatus::SharedPtr msg) {
        OnStatus(msg);
      });

  timer_ = create_wall_timer(
      std::chrono::seconds(config_.heartbeat_interval_seconds), [this] {
        SendHeartbeat();
      });

  RCLCPP_INFO(get_logger(), "heartbeat_bridge_node ready: topic=/device/status interval=%ds",
              config_.heartbeat_interval_seconds);
}

void HeartbeatBridgeNode::OnStatus(
    const edge_agent_msgs::msg::DeviceStatus::SharedPtr msg) {
  const std::string device_id =
      msg->device_id.empty() ? config_.device_sn : msg->device_id;
  LatestStatus status;
  status.battery_pct = msg->battery_pct;
  status.storage_free_gb = msg->storage_free_gb;
  status.signal_quality = msg->signal_quality;
  status.clock_drift_ns = msg->clock_drift_ns;
  status.cpu_pct = msg->cpu_pct;
  status.mem_pct = msg->mem_pct;
  status.temp_c = msg->temp_c;
  status.ts = msg->ts;
  latest_by_device_[device_id] = status;

  if (IsSpaceBoxDevice(device_id, config_.device_sn)) {
    last_payload_.battery_pct = msg->battery_pct;
    last_payload_.storage_free_gb = msg->storage_free_gb;
    last_payload_.cpu_pct = msg->cpu_pct;
    last_payload_.mem_pct = msg->mem_pct;
    last_payload_.ts_ns = msg->ts;
  } else if (last_payload_.ts_ns == 0) {
    last_payload_.ts_ns = msg->ts;
  }

  RebuildSensorStatus();
  if (!sent_first_status_) {
    sent_first_status_ = true;
    first_send_timer_ = create_wall_timer(std::chrono::seconds(2), [this] {
      first_send_timer_->cancel();
      SendHeartbeat();
    });
  }
}

void HeartbeatBridgeNode::RebuildSensorStatus() {
  last_payload_.sensor_status.clear();
  last_payload_.sensor_status["device_sn"] = config_.device_sn;
  last_payload_.sensor_status["device_id"] = config_.device_sn;
  last_payload_.sensor_status["status"] = "ONLINE";
  last_payload_.sensor_status["device_count"] =
      std::to_string(latest_by_device_.size());

  std::ostringstream devices;
  bool first = true;
  for (const auto& [device_id, status] : latest_by_device_) {
    if (!first) devices << ",";
    first = false;
    devices << device_id;

    const std::string prefix = device_id + ".";
    last_payload_.sensor_status[prefix + "status"] = "ONLINE";
    last_payload_.sensor_status[prefix + "battery_pct"] =
        std::to_string(static_cast<unsigned>(status.battery_pct));
    last_payload_.sensor_status[prefix + "signal_quality"] =
        std::to_string(static_cast<unsigned>(status.signal_quality));
    last_payload_.sensor_status[prefix + "clock_drift_ns"] =
        std::to_string(status.clock_drift_ns);
    last_payload_.sensor_status[prefix + "temp_c"] =
        std::to_string(static_cast<int>(status.temp_c));
    last_payload_.sensor_status[prefix + "ts_ns"] = std::to_string(status.ts);
    last_payload_.sensor_status[prefix + "simulated"] =
        BoolString(device_id.find("_SIM_") != std::string::npos);
  }
  last_payload_.sensor_status["devices"] = devices.str();
}

void HeartbeatBridgeNode::SendHeartbeat() {
  if (!transport_) return;
  const bool ok = transport_->heartbeat(last_payload_);
  if (ok) {
    RCLCPP_INFO(get_logger(),
                "cloud heartbeat OK device=%s cpu=%.0f mem=%.0f battery=%u devices=%zu",
                config_.device_sn.c_str(), last_payload_.cpu_pct,
                last_payload_.mem_pct,
                static_cast<unsigned>(last_payload_.battery_pct),
                latest_by_device_.size());
  } else {
    RCLCPP_WARN(get_logger(), "cloud heartbeat FAIL device=%s",
                config_.device_sn.c_str());
  }
}

}  // namespace cloud_bridge_ros
