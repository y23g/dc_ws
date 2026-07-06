// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 时间同步节点 (S01): 1Hz 采样时钟源 → 发布 /clock/sync; 失步发 /system_alert。
#include <chrono>
#include <memory>
#include <string>

#include "rclcpp/rclcpp.hpp"

#include "edge_agent_msgs/msg/clock_sync.hpp"
#include "edge_agent_msgs/msg/system_alert.hpp"
#include "time_sync/ptp_clock_source.hpp"
#include "time_sync/simulated_clock_source.hpp"
#include "time_sync/sync_monitor.hpp"

namespace time_sync {

class TimeSyncNode : public rclcpp::Node {
 public:
  TimeSyncNode() : rclcpp::Node("time_sync") {
    const std::string source = declare_parameter<std::string>("clock_source", "simulated");
    const int master_id = declare_parameter<int>("master_id", 1);  // GLASSES
    const int64_t threshold_ns = declare_parameter<int64_t>("threshold_ns", kDefaultThresholdNs);
    const double rate_hz = declare_parameter<double>("rate_hz", 1.0);
    const int64_t sim_offset_ns = declare_parameter<int64_t>("sim_offset_ns", 0);
    const int sim_drift_ppm = declare_parameter<int>("sim_drift_ppm", 2);

    if (source == "ptp") {
      source_ = std::make_unique<PtpClockSource>(static_cast<uint8_t>(master_id));
    } else {
      source_ = std::make_unique<SimulatedClockSource>(
          static_cast<uint8_t>(master_id), sim_offset_ns, sim_drift_ppm);
    }
    monitor_ = std::make_unique<SyncMonitor>(threshold_ns);

    clock_pub_ = create_publisher<edge_agent_msgs::msg::ClockSync>("/clock/sync", 10);
    alert_pub_ = create_publisher<edge_agent_msgs::msg::SystemAlert>("/system_alert", 10);

    const auto period = std::chrono::duration<double>(1.0 / rate_hz);
    timer_ = create_wall_timer(
        std::chrono::duration_cast<std::chrono::nanoseconds>(period),
        [this]() { tick(); });

    RCLCPP_INFO(get_logger(), "time_sync 启动: source=%s threshold=%ldns",
                source_->name().c_str(), static_cast<long>(monitor_->threshold_ns()));
  }

 private:
  void tick() {
    const ClockSample s = source_->sample();
    const SyncEvaluation eval = monitor_->evaluate(s);

    edge_agent_msgs::msg::ClockSync msg;
    msg.master_id = s.master_id;
    msg.grtc_ts_ns = s.grtc_ts_ns;
    msg.offset_ns = s.offset_ns;
    msg.drift_ppm = s.drift_ppm;
    msg.in_sync = eval.in_sync;
    clock_pub_->publish(msg);

    if (eval.alert_raised) {
      publish_alert(s, edge_agent_msgs::msg::SystemAlert::LEVEL_WARN,
                    "时钟失步: offset 超过阈值");
    } else if (eval.alert_cleared) {
      publish_alert(s, edge_agent_msgs::msg::SystemAlert::LEVEL_INFO,
                    "时钟已恢复同步");
    }
  }

  void publish_alert(const ClockSample& s, uint8_t level, const std::string& text) {
    edge_agent_msgs::msg::SystemAlert a;
    a.device_id = "SPACE";
    a.level = level;
    a.reason = edge_agent_msgs::msg::SystemAlert::REASON_CLOCK_DRIFT;
    a.message = text + " (offset=" + std::to_string(s.offset_ns) + "ns)";
    a.ts = s.grtc_ts_ns;
    alert_pub_->publish(a);
    RCLCPP_WARN(get_logger(), "%s", a.message.c_str());
  }

  std::unique_ptr<ClockSource> source_;
  std::unique_ptr<SyncMonitor> monitor_;
  rclcpp::Publisher<edge_agent_msgs::msg::ClockSync>::SharedPtr clock_pub_;
  rclcpp::Publisher<edge_agent_msgs::msg::SystemAlert>::SharedPtr alert_pub_;
  rclcpp::TimerBase::SharedPtr timer_;
};

}  // namespace time_sync

int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<time_sync::TimeSyncNode>());
  rclcpp::shutdown();
  return 0;
}
