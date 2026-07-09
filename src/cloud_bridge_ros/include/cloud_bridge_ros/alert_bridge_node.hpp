#ifndef CLOUD_BRIDGE_ROS__ALERT_BRIDGE_NODE_HPP_
#define CLOUD_BRIDGE_ROS__ALERT_BRIDGE_NODE_HPP_

#include <memory>

#include "cloud_bridge_ros/cloud_bridge_config.hpp"
#include "edge_agent_core/transport.hpp"
#include "edge_agent_msgs/msg/system_alert.hpp"
#include "rclcpp/rclcpp.hpp"

namespace cloud_bridge_ros {

class AlertBridgeNode : public rclcpp::Node {
 public:
  explicit AlertBridgeNode(
      std::shared_ptr<edge_agent_core::Transport> transport,
      const rclcpp::NodeOptions& options = rclcpp::NodeOptions());

 private:
  void OnAlert(const edge_agent_msgs::msg::SystemAlert::SharedPtr msg);

  CloudBridgeConfig config_;
  std::shared_ptr<edge_agent_core::Transport> transport_;
  rclcpp::Subscription<edge_agent_msgs::msg::SystemAlert>::SharedPtr sub_;
};

}  // namespace cloud_bridge_ros

#endif  // CLOUD_BRIDGE_ROS__ALERT_BRIDGE_NODE_HPP_
