#ifndef CLOUD_BRIDGE_ROS__ALERT_BRIDGE_NODE_HPP_
#define CLOUD_BRIDGE_ROS__ALERT_BRIDGE_NODE_HPP_

#include <memory>

#include <rclcpp/rclcpp.hpp>
#include <edge_agent_msgs/msg/system_alert.hpp>
#include <edge_agent_core/transport.hpp>

namespace cloud_bridge_ros {

/// 订阅 /system_alert，level >= LEVEL_ERROR 时调用 transport->post_alert()
class AlertBridgeNode : public rclcpp::Node {
 public:
  explicit AlertBridgeNode(
      std::shared_ptr<edge_agent_core::Transport> transport,
      const rclcpp::NodeOptions& options = rclcpp::NodeOptions());
 private:
  void on_alert(const edge_agent_msgs::msg::SystemAlert::SharedPtr msg);
  std::shared_ptr<edge_agent_core::Transport> transport_;
  rclcpp::Subscription<edge_agent_msgs::msg::SystemAlert>::SharedPtr sub_;
};

}  // namespace cloud_bridge_ros

#endif  // ALERT_BRIDGE_NODE_HPP_
