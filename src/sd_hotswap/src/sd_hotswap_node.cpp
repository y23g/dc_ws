// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// SD 热插拔节点 (S06): 轮询块设备在位状态驱动 FSM; 突发拔卡告警。
#include <chrono>
#include <memory>
#include <string>

#include "rclcpp/rclcpp.hpp"

#include "edge_agent_msgs/msg/system_alert.hpp"
#include "sd_hotswap/block_device.hpp"
#include "sd_hotswap/hotswap_fsm.hpp"

namespace sd_hotswap {

class SdHotswapNode : public rclcpp::Node {
 public:
  SdHotswapNode() : rclcpp::Node("sd_hotswap") {
    const std::string dev = declare_parameter<std::string>("device_path", "/dev/mmcblk1");
    const double poll_s = declare_parameter<double>("poll_s", 1.0);
    auto_mount_ = declare_parameter<bool>("auto_mount", true);

    device_ = std::make_unique<PathBlockDevice>(dev);
    alert_pub_ = create_publisher<edge_agent_msgs::msg::SystemAlert>("/system_alert", 10);

    last_present_ = device_->present();
    if (last_present_) {
      fsm_.on_event(SdEvent::kInserted);
      if (auto_mount_) fsm_.on_event(SdEvent::kMounted);
    }

    timer_ = create_wall_timer(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::duration<double>(poll_s)),
        [this] { poll(); });

    RCLCPP_INFO(get_logger(), "sd_hotswap 启动: device=%s state=%s",
                device_->name().c_str(), HotswapFsm::to_string(fsm_.state()));
  }

  /// 暴露给录制端: 切换录制状态。
  void set_recording(bool on) {
    fsm_.on_event(on ? SdEvent::kStartRecording : SdEvent::kStopRecording);
  }
  SdState state() const { return fsm_.state(); }

 private:
  void poll() {
    const bool now = device_->present();
    if (now == last_present_) return;
    last_present_ = now;

    if (now) {
      fsm_.on_event(SdEvent::kInserted);
      if (auto_mount_) fsm_.on_event(SdEvent::kMounted);
      RCLCPP_INFO(get_logger(), "SD 插入 → %s", HotswapFsm::to_string(fsm_.state()));
    } else {
      const auto r = fsm_.on_event(SdEvent::kRemoved);
      if (r.surprise_eject) {
        edge_agent_msgs::msg::SystemAlert a;
        a.device_id = "SPACE";
        a.level = edge_agent_msgs::msg::SystemAlert::LEVEL_ERROR;
        a.reason = edge_agent_msgs::msg::SystemAlert::REASON_SD_EJECT;
        a.message = "录制中 SD 卡被拔出, 切换 eMMC 溢出缓冲";
        a.ts = 0;
        alert_pub_->publish(a);
        RCLCPP_ERROR(get_logger(), "%s", a.message.c_str());
      } else {
        RCLCPP_INFO(get_logger(), "SD 移除 → ABSENT");
      }
    }
  }

  HotswapFsm fsm_;
  std::unique_ptr<BlockDevice> device_;
  bool last_present_ = false;
  bool auto_mount_ = true;
  rclcpp::Publisher<edge_agent_msgs::msg::SystemAlert>::SharedPtr alert_pub_;
  rclcpp::TimerBase::SharedPtr timer_;
};

}  // namespace sd_hotswap

int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<sd_hotswap::SdHotswapNode>());
  rclcpp::shutdown();
  return 0;
}
