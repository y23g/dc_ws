#ifndef CLOUD_BRIDGE_ROS__HEARTBEAT_BRIDGE_NODE_HPP_
#define CLOUD_BRIDGE_ROS__HEARTBEAT_BRIDGE_NODE_HPP_

#include <memory>
#include <string>

#include <rclcpp/rclcpp.hpp>
#include <edge_agent_msgs/msg/device_status.hpp>
#include <edge_agent_core/transport.hpp>

namespace cloud_bridge_ros {

/// 订阅 /device_status，每 30s 调一次 transport->heartbeat()
class HeartbeatBridgeNode : public rclcpp::Node {
 public:
  explicit HeartbeatBridgeNode(
      std::shared_ptr<edge_agent_core::Transport> transport,
      const rclcpp::NodeOptions& options = rclcpp::NodeOptions());
 private:
  void on_status(const edge_agent_msgs::msg::DeviceStatus::SharedPtr msg);
  std::shared_ptr<edge_agent_core::Transport> transport_;
  rclcpp::Subscription<edge_agent_msgs::msg::DeviceStatus>::SharedPtr sub_;
  rclcpp::TimerBase::SharedPtr timer_;
  edge_agent_core::HeartbeatPayload last_payload_;
};

}  // namespace cloud_bridge_ros

#endif  // HEARTBEAT_BRIDGE_NODE_HPP_
