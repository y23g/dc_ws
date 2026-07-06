// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 启动自检节点 (S03): 运行三阶段自检 → /diagnostics; 严重失败发告警。
#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <thread>

#include "rclcpp/rclcpp.hpp"

#include "diagnostic_msgs/msg/diagnostic_array.hpp"
#include "edge_agent_msgs/msg/system_alert.hpp"
#include "self_test/self_test.hpp"

namespace self_test {

class SelfTestNode : public rclcpp::Node {
 public:
  SelfTestNode() : rclcpp::Node("self_test") {
    const std::string data_path = declare_parameter<std::string>("data_path", "/tmp");
    const double min_free_gb = declare_parameter<double>("min_free_gb", 1.0);

    diag_pub_ = create_publisher<diagnostic_msgs::msg::DiagnosticArray>("/diagnostics", 10);
    alert_pub_ = create_publisher<edge_agent_msgs::msg::SystemAlert>("/system_alert", 10);

    // ① 硬件: 存储在位与空间; ② 驱动: 设备节点; ③ 服务: 可写; ④ 服务: IO 速度; ⑤ 服务: ROS 时钟。
    test_.add({"storage_present", Category::kHardware, Severity::kCritical,
               check_path_exists(data_path)});
    test_.add({"storage_free", Category::kHardware, Severity::kCritical,
               check_min_free_gb(data_path, min_free_gb)});
    test_.add({"storage_writable", Category::kService, Severity::kCritical,
               check_writable(data_path)});
    test_.add({"io_speed", Category::kService, Severity::kWarning,
               check_io_speed(data_path, 1.0)});  // >= 1 MB/s
    test_.add({"ros_clock", Category::kService, Severity::kWarning,
               check_ros_clock_alive()});

    // 启动后延迟 3 秒开始自检，让 UI 等订阅者有时间建立连接看到逐项 publish。
    startup_timer_ = create_wall_timer(std::chrono::milliseconds(3000), [this] {
      startup_timer_->cancel();
      run_once();
    });
    // 每 1 秒重发最近一次完整 report（方便后到的订阅者拿到）。
    republish_timer_ = create_wall_timer(std::chrono::seconds(1), [this] {
      republish_last_report();
    });
  }

  void run_once() {
    // 逐项检查：每完成一项就累积 publish 一次，让 UI 端能看到真实进度。
    // 用 timer 异步调度而不是阻塞 sleep，避免长时间占用 executor。
    progress_idx_ = 0;
    last_partial_ = SelfTestReport{};
    const auto items_copy = test_.items();
    progress_items_ = items_copy;  // 拷贝到成员
    progress_timer_ = create_wall_timer(std::chrono::milliseconds(1500), [this]() {
      if (progress_idx_ >= progress_items_.size()) {
        progress_timer_->cancel();
        return;
      }
      const auto& item = progress_items_[progress_idx_];
      RCLCPP_INFO(get_logger(), "自检[%zu/%zu] %s/%s ...",
                  progress_idx_ + 1, progress_items_.size(),
                  to_string(item.category), item.name.c_str());
      const CheckResult res = item.fn();
      last_partial_.items.push_back({item.name, item.category, item.severity, res});
      last_report_ = last_partial_;
      publish_diagnostics(last_partial_);
      ++progress_idx_;
      if (progress_idx_ >= progress_items_.size()) {
        RCLCPP_INFO(get_logger(), "自检: 通过 %zu / 失败 %zu",
                    last_partial_.passed_count(), last_partial_.failed_count());
        if (last_partial_.has_critical_failure()) {
          edge_agent_msgs::msg::SystemAlert a;
          a.device_id = "SPACE";
          a.level = edge_agent_msgs::msg::SystemAlert::LEVEL_CRITICAL;
          a.reason = edge_agent_msgs::msg::SystemAlert::REASON_SELFTEST_FAIL;
          a.message = "启动自检存在严重失败, 拒绝创建会话";
          a.ts = 0;
          alert_pub_->publish(a);
          RCLCPP_ERROR(get_logger(), "%s", a.message.c_str());
        }
      }
    });
  }

 private:
  void publish_diagnostics(const SelfTestReport& report) {
    diagnostic_msgs::msg::DiagnosticArray arr;
    arr.header.stamp = now();
    for (const auto& it : report.items) {
      diagnostic_msgs::msg::DiagnosticStatus st;
      st.name = std::string(to_string(it.category)) + "/" + it.name;
      st.level = it.result.passed
                     ? diagnostic_msgs::msg::DiagnosticStatus::OK
                     : (it.severity == Severity::kCritical
                            ? diagnostic_msgs::msg::DiagnosticStatus::ERROR
                            : diagnostic_msgs::msg::DiagnosticStatus::WARN);
      st.message = it.result.detail;
      st.hardware_id = "SPACE";
      arr.status.push_back(st);
    }
    diag_pub_->publish(arr);
  }

  SelfTest test_;
  rclcpp::Publisher<diagnostic_msgs::msg::DiagnosticArray>::SharedPtr diag_pub_;
  rclcpp::Publisher<edge_agent_msgs::msg::SystemAlert>::SharedPtr alert_pub_;
  rclcpp::TimerBase::SharedPtr startup_timer_;
  rclcpp::TimerBase::SharedPtr republish_timer_;
  rclcpp::TimerBase::SharedPtr progress_timer_;
  std::optional<SelfTestReport> last_report_;
  SelfTestReport last_partial_;
  std::vector<CheckItem> progress_items_;
  size_t progress_idx_ = 0;

  void republish_last_report() {
    if (last_report_.has_value()) {
      publish_diagnostics(*last_report_);
    }
  }
};

}  // namespace self_test

int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<self_test::SelfTestNode>());
  rclcpp::shutdown();
  return 0;
}
