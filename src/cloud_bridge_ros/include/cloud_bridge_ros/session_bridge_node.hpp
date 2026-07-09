#ifndef CLOUD_BRIDGE_ROS__SESSION_BRIDGE_NODE_HPP_
#define CLOUD_BRIDGE_ROS__SESSION_BRIDGE_NODE_HPP_

#include <memory>
#include <mutex>
#include <string>

#include "cloud_bridge_ros/cloud_bridge_config.hpp"
#include "edge_agent_core/transport.hpp"
#include "edge_agent_msgs/msg/session_state.hpp"
#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/string.hpp"

namespace cloud_bridge_ros {

class SessionBridgeNode : public rclcpp::Node {
 public:
  explicit SessionBridgeNode(
      std::shared_ptr<edge_agent_core::Transport> transport,
      const rclcpp::NodeOptions& options = rclcpp::NodeOptions());

 private:
  void OnState(const edge_agent_msgs::msg::SessionState::SharedPtr msg);
  void RetryPendingUploads();
  void PublishUploadState(const std::string& state);
  void UploadLatestForSession(edge_agent_msgs::msg::SessionState msg);
  bool UploadRecord(const std::string& local_session_id,
                    const std::string& cloud_session_id,
                    const std::string& mcap_path,
                    const edge_agent_core::Session& session,
                    std::string* final_cloud_session_id,
                    std::string* file_sha256,
                    std::string* error);

  CloudBridgeConfig config_;
  std::shared_ptr<edge_agent_core::Transport> transport_;
  rclcpp::Subscription<edge_agent_msgs::msg::SessionState>::SharedPtr sub_;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr upload_state_pub_;
  rclcpp::TimerBase::SharedPtr retry_timer_;
  rclcpp::TimerBase::SharedPtr startup_retry_timer_;
  std::mutex upload_mutex_;
  bool upload_running_ = false;
  edge_agent_msgs::msg::SessionState last_session_;
};

}  // namespace cloud_bridge_ros

#endif  // CLOUD_BRIDGE_ROS__SESSION_BRIDGE_NODE_HPP_
