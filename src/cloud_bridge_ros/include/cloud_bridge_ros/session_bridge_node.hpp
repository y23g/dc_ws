#ifndef CLOUD_BRIDGE_ROS__SESSION_BRIDGE_NODE_HPP_
#define CLOUD_BRIDGE_ROS__SESSION_BRIDGE_NODE_HPP_

#include <memory>
#include <string>

#include <rclcpp/rclcpp.hpp>
#include <edge_agent_msgs/msg/session_state.hpp>
#include <edge_agent_core/transport.hpp>
#include <uploader/session_uploader.hpp>

namespace cloud_bridge_ros {

/// 订阅 /session/state，状态机：READY/RECORDING/STOPPING → 上传编排
class SessionBridgeNode : public rclcpp::Node {
 public:
  explicit SessionBridgeNode(
      std::shared_ptr<edge_agent_core::Transport> transport,
      const rclcpp::NodeOptions& options = rclcpp::NodeOptions());
 private:
  void on_state(const edge_agent_msgs::msg::SessionState::SharedPtr msg);
  std::shared_ptr<edge_agent_core::Transport> transport_;
  std::shared_ptr<uploader::SessionUploader> uploader_;
  rclcpp::Subscription<edge_agent_msgs::msg::SessionState>::SharedPtr sub_;
  std::string current_cloud_session_id_;
};

}  // namespace cloud_bridge_ros

#endif  // SESSION_BRIDGE_NODE_HPP_
