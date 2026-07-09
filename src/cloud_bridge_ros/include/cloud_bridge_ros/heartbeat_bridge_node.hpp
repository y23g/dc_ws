#ifndef CLOUD_BRIDGE_ROS__HEARTBEAT_BRIDGE_NODE_HPP_
#define CLOUD_BRIDGE_ROS__HEARTBEAT_BRIDGE_NODE_HPP_

#include <cstdint>
#include <map>
#include <memory>
#include <string>

#include "cloud_bridge_ros/cloud_bridge_config.hpp"
#include "edge_agent_core/transport.hpp"
#include "edge_agent_msgs/msg/device_status.hpp"
#include "rclcpp/rclcpp.hpp"

namespace cloud_bridge_ros {

class HeartbeatBridgeNode : public rclcpp::Node {
 public:
  explicit HeartbeatBridgeNode(
      std::shared_ptr<edge_agent_core::Transport> transport,
      const rclcpp::NodeOptions& options = rclcpp::NodeOptions());

 private:
  struct LatestStatus {
    uint8_t battery_pct = 0;
    float storage_free_gb = 0.0F;
    uint8_t signal_quality = 0;
    int64_t clock_drift_ns = 0;
    uint8_t cpu_pct = 0;
    uint8_t mem_pct = 0;
    int8_t temp_c = 0;
    uint64_t ts = 0;
  };

  void OnStatus(const edge_agent_msgs::msg::DeviceStatus::SharedPtr msg);
  void SendHeartbeat();
  void RebuildSensorStatus();

  CloudBridgeConfig config_;
  std::shared_ptr<edge_agent_core::Transport> transport_;
  rclcpp::Subscription<edge_agent_msgs::msg::DeviceStatus>::SharedPtr sub_;
  rclcpp::TimerBase::SharedPtr timer_;
  rclcpp::TimerBase::SharedPtr first_send_timer_;
  edge_agent_core::HeartbeatPayload last_payload_;
  std::map<std::string, LatestStatus> latest_by_device_;
  bool sent_first_status_ = false;
};

}  // namespace cloud_bridge_ros

#endif  // CLOUD_BRIDGE_ROS__HEARTBEAT_BRIDGE_NODE_HPP_
