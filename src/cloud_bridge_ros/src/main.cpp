// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 3 个 ROS2 节点的 main() 入口 — ros2 run 从这里进
//
// 用法:
//   ros2 run cloud_bridge_ros heartbeat_bridge_node --ros-args -p jeecgboot_url:=...
//   ros2 run cloud_bridge_ros session_bridge_node   --ros-args -p ...
//   ros2 run cloud_bridge_ros alert_bridge_node     --ros-args -p ...
#include <memory>
#include <string>

#include "rclcpp/rclcpp.hpp"

#include "cloud_bridge_ros/heartbeat_bridge_node.hpp"
#include "cloud_bridge_ros/session_bridge_node.hpp"
#include "cloud_bridge_ros/alert_bridge_node.hpp"
#include "cloud_bridge_ros/operator_sync_node.hpp"

namespace {

// 让 ros2 run 找到对应节点: argv[0] = "heartbeat_bridge_node" → 起 HeartbeatBridgeNode
std::string getNodeType(int argc, char** argv) {
  // argv[0] 是可执行文件绝对路径, 但有时会带 .exe (Windows)
  if (argc < 1) return "heartbeat_bridge_node";
  std::string exe = argv[0];
  auto slash = exe.find_last_of('/');
  if (slash != std::string::npos) exe = exe.substr(slash + 1);
  if (exe.size() > 4 && exe.substr(exe.size() - 4) == ".exe") {
    exe = exe.substr(0, exe.size() - 4);
  }
  return exe;
}

}  // namespace

int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  std::string node_type = getNodeType(argc, argv);

  rclcpp::NodeOptions options;
  std::shared_ptr<rclcpp::Node> node;

  if (node_type == "heartbeat_bridge_node") {
    node = std::make_shared<cloud_bridge_ros::HeartbeatBridgeNode>(nullptr, options);
  } else if (node_type == "session_bridge_node") {
    node = std::make_shared<cloud_bridge_ros::SessionBridgeNode>(nullptr, options);
  } else if (node_type == "alert_bridge_node") {
    node = std::make_shared<cloud_bridge_ros::AlertBridgeNode>(nullptr, options);
  } else if (node_type == "operator_sync_node") {
    node = std::make_shared<cloud_bridge_ros::OperatorSyncNode>(nullptr, options);
  } else {
    RCLCPP_ERROR(rclcpp::get_logger("cloud_bridge"),
                 "未知节点类型: %s (argv[0]=%s) — 应为 heartbeat/session/alert_bridge_node",
                 node_type.c_str(), argv[0]);
    return 1;
  }

  rclcpp::spin(node);
  rclcpp::shutdown();
  return 0;
}
