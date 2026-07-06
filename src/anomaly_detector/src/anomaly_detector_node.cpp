// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 异常检测节点 (S04): 监控设备心跳, 掉线(超时3s)告警 + 重连退避。
#include <chrono>
#include <memory>
#include <string>
#include <vector>

#include "rclcpp/rclcpp.hpp"

#include "edge_agent_msgs/msg/device_status.hpp"
#include "edge_agent_msgs/msg/system_alert.hpp"
#include "anomaly_detector/backoff.hpp"
#include "anomaly_detector/liveness_monitor.hpp"

namespace anomaly_detector {

class AnomalyDetectorNode : public rclcpp::Node {
 public:
  AnomalyDetectorNode()
      : rclcpp::Node("anomaly_detector"),
        backoff_(declare_parameter<int>("reconnect_base_ms", 500),
                 declare_parameter<int>("reconnect_max_ms", 30000)) {
    timeout_ns_ =
        static_cast<int64_t>(declare_parameter<double>("timeout_s", 3.0) * 1e9);
    const auto devices =
        declare_parameter<std::vector<std::string>>("devices", {"GLASSES", "BAND-L", "BAND-R"});

    alert_pub_ = create_publisher<edge_agent_msgs::msg::SystemAlert>("/system_alert", 10);
    status_sub_ = create_subscription<edge_agent_msgs::msg::DeviceStatus>(
        "/device/status", 10, [this](const edge_agent_msgs::msg::DeviceStatus& m) {
          monitor_.heartbeat(m.device_id, now_ns());
        });

    const int64_t now = now_ns();
    for (const auto& d : devices) monitor_.watch(d, timeout_ns_, now);

    timer_ = create_wall_timer(std::chrono::milliseconds(500), [this] { tick(); });
    RCLCPP_INFO(get_logger(), "anomaly_detector 启动: 监控 %zu 设备, 超时 %.1fs",
                monitor_.size(), timeout_ns_ / 1e9);
  }

 private:
  void tick() {
    for (const auto& ev : monitor_.check(now_ns())) {
      if (ev.timed_out) {
        const int64_t retry = backoff_.next_ms();
        edge_agent_msgs::msg::SystemAlert a;
        a.device_id = ev.name;
        a.level = edge_agent_msgs::msg::SystemAlert::LEVEL_ERROR;
        a.reason = edge_agent_msgs::msg::SystemAlert::REASON_HEARTBEAT_TIMEOUT;
        a.message = ev.name + " 心跳超时, " + std::to_string(retry) + "ms 后重连";
        a.ts = static_cast<uint64_t>(now_ns());
        alert_pub_->publish(a);
        RCLCPP_ERROR(get_logger(), "%s", a.message.c_str());
      } else if (ev.recovered) {
        backoff_.reset();
        RCLCPP_INFO(get_logger(), "%s 心跳恢复", ev.name.c_str());
      }
    }
  }

  int64_t now_ns() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
  }

  LivenessMonitor monitor_;
  ExponentialBackoff backoff_;
  int64_t timeout_ns_ = 3'000'000'000;
  rclcpp::Publisher<edge_agent_msgs::msg::SystemAlert>::SharedPtr alert_pub_;
  rclcpp::Subscription<edge_agent_msgs::msg::DeviceStatus>::SharedPtr status_sub_;
  rclcpp::TimerBase::SharedPtr timer_;
};

}  // namespace anomaly_detector

int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<anomaly_detector::AnomalyDetectorNode>());
  rclcpp::shutdown();
  return 0;
}
