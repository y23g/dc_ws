#ifndef CLOUD_BRIDGE_ROS__OPERATOR_SYNC_NODE_HPP_
#define CLOUD_BRIDGE_ROS__OPERATOR_SYNC_NODE_HPP_

#include <memory>
#include <string>

#include "cloud_bridge_ros/cloud_bridge_config.hpp"
#include "edge_agent_transport_http/http_mtls_transport.hpp"
#include "rclcpp/rclcpp.hpp"

namespace cloud_bridge_ros {

class OperatorSyncNode : public rclcpp::Node {
 public:
  explicit OperatorSyncNode(
      std::shared_ptr<edge_agent_transport_http::HttpMtlsTransport> transport,
      const rclcpp::NodeOptions& options = rclcpp::NodeOptions());

 private:
  void SyncOnce();

  CloudBridgeConfig config_;
  std::shared_ptr<edge_agent_transport_http::HttpMtlsTransport> transport_;
  rclcpp::TimerBase::SharedPtr startup_timer_;
  rclcpp::TimerBase::SharedPtr sync_timer_;
  std::string operator_map_path_;
};

}  // namespace cloud_bridge_ros

#endif  // CLOUD_BRIDGE_ROS__OPERATOR_SYNC_NODE_HPP_
