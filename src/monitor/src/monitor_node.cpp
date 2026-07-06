// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 设备状态监控节点 (S11 + IF-29): 周期发布 /device/status, 存储不足告警。
#include <chrono>
#include <memory>
#include <string>

#include "rclcpp/rclcpp.hpp"

#include "edge_agent_msgs/msg/clock_sync.hpp"
#include "edge_agent_msgs/msg/device_status.hpp"
#include "edge_agent_msgs/msg/system_alert.hpp"
#include "monitor/system_stats.hpp"

namespace monitor {

class MonitorNode : public rclcpp::Node {
 public:
  MonitorNode() : rclcpp::Node("monitor") {
    device_id_ = declare_parameter<std::string>("device_id", "SPACE");
    const std::string storage_path = declare_parameter<std::string>("storage_path", "/");
    period_s_ = declare_parameter<double>("period_s", 300.0);  // IF-29 5min
    storage_alert_gb_ = declare_parameter<double>("storage_alert_gb", 5.0);

    collector_ = std::make_unique<SystemStatsCollector>(storage_path);

    status_pub_ = create_publisher<edge_agent_msgs::msg::DeviceStatus>("/device/status", 10);
    alert_pub_ = create_publisher<edge_agent_msgs::msg::SystemAlert>("/system_alert", 10);
    clock_sub_ = create_subscription<edge_agent_msgs::msg::ClockSync>(
        "/clock/sync", 10, [this](const edge_agent_msgs::msg::ClockSync& m) {
          clock_drift_ns_ = m.offset_ns;
        });

    timer_ = create_wall_timer(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::duration<double>(period_s_)),
        [this]() { tick(); });
    // 启动后立即先发一条（不等到 period），让 UI 在 INIT 自检阶段就能拿到 BAT/STO
    first_publish_timer_ = create_wall_timer(std::chrono::milliseconds(100), [this]() {
      first_publish_timer_->cancel();
      tick();
    });

    RCLCPP_INFO(get_logger(), "monitor 启动: device=%s period=%.0fs",
                device_id_.c_str(), period_s_);
  }

 private:
  void tick() {
    const SystemSnapshot s = collector_->sample();

    edge_agent_msgs::msg::DeviceStatus msg;
    msg.device_id = device_id_;
    msg.battery_pct = 100;       // 盒子市电供电; 实际由 BMS 填充
    msg.storage_free_gb = static_cast<float>(s.storage_free_gb);
    msg.signal_quality = 100;    // 由传感器健康检查填充 (S03/S04)
    msg.clock_drift_ns = clock_drift_ns_;
    msg.cpu_pct = s.cpu_pct;
    msg.mem_pct = s.mem_pct;
    msg.temp_c = 0;              // 由热区传感器填充
    msg.ts = now_ns();
    status_pub_->publish(msg);

    if (s.storage_free_gb >= 0 && s.storage_free_gb < storage_alert_gb_) {
      edge_agent_msgs::msg::SystemAlert a;
      a.device_id = device_id_;
      a.level = edge_agent_msgs::msg::SystemAlert::LEVEL_WARN;
      a.reason = edge_agent_msgs::msg::SystemAlert::REASON_STORAGE_FULL;
      a.message = "存储剩余不足: " + std::to_string(s.storage_free_gb) + "GB";
      a.ts = msg.ts;
      alert_pub_->publish(a);
      RCLCPP_WARN(get_logger(), "%s", a.message.c_str());
    }
  }

  uint64_t now_ns() {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::system_clock::now().time_since_epoch())
            .count());
  }

  std::string device_id_;
  double period_s_ = 300.0;
  double storage_alert_gb_ = 5.0;
  int64_t clock_drift_ns_ = 0;
  std::unique_ptr<SystemStatsCollector> collector_;
  rclcpp::Publisher<edge_agent_msgs::msg::DeviceStatus>::SharedPtr status_pub_;
  rclcpp::Publisher<edge_agent_msgs::msg::SystemAlert>::SharedPtr alert_pub_;
  rclcpp::Subscription<edge_agent_msgs::msg::ClockSync>::SharedPtr clock_sub_;
  rclcpp::TimerBase::SharedPtr timer_;
  rclcpp::TimerBase::SharedPtr first_publish_timer_;
};

}  // namespace monitor

int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<monitor::MonitorNode>());
  rclcpp::shutdown();
  return 0;
}
