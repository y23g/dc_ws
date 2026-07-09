// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

#include "edge_agent_msgs/msg/device_status.hpp"
#include "rclcpp/rclcpp.hpp"

namespace fake_device_plugin {
namespace {

struct SimDevice {
  std::string id;
  uint8_t battery_pct;
  uint8_t signal_quality;
  int8_t temp_c;
};

uint64_t NowNs() {
  return static_cast<uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(
          std::chrono::system_clock::now().time_since_epoch())
          .count());
}

}  // namespace

class FakeDeviceStatusNode : public rclcpp::Node {
 public:
  FakeDeviceStatusNode() : rclcpp::Node("fake_device_status") {
    period_s_ = declare_parameter<double>("period_s", 30.0);
    devices_ = {
        {"GLASSES_SIM_001", 100, 98, 32},
        {"GLOVE_SIM_L_001", 100, 96, 31},
        {"GLOVE_SIM_R_001", 100, 96, 31},
        {"BAND_SIM_L_001", 100, 97, 30},
        {"BAND_SIM_R_001", 100, 97, 30},
    };

    status_pub_ =
        create_publisher<edge_agent_msgs::msg::DeviceStatus>("/device/status", 10);
    timer_ = create_wall_timer(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::duration<double>(period_s_)),
        [this] { PublishAll(); });
    first_publish_timer_ =
        create_wall_timer(std::chrono::milliseconds(500), [this] {
          first_publish_timer_->cancel();
          PublishAll();
        });

    RCLCPP_INFO(get_logger(),
                "fake_device_status started: simulated GLASSES/GLOVE/BAND count=%zu period=%.0fs",
                devices_.size(), period_s_);
  }

 private:
  void PublishAll() {
    const uint64_t ts = NowNs();
    for (const auto& device : devices_) {
      edge_agent_msgs::msg::DeviceStatus msg;
      msg.device_id = device.id;
      msg.battery_pct = device.battery_pct;
      msg.storage_free_gb = 0.0F;
      msg.signal_quality = device.signal_quality;
      msg.clock_drift_ns = 0;
      msg.cpu_pct = 0;
      msg.mem_pct = 0;
      msg.temp_c = device.temp_c;
      msg.ts = ts;
      status_pub_->publish(msg);
    }
  }

  double period_s_ = 30.0;
  std::vector<SimDevice> devices_;
  rclcpp::Publisher<edge_agent_msgs::msg::DeviceStatus>::SharedPtr status_pub_;
  rclcpp::TimerBase::SharedPtr timer_;
  rclcpp::TimerBase::SharedPtr first_publish_timer_;
};

}  // namespace fake_device_plugin

int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<fake_device_plugin::FakeDeviceStatusNode>());
  rclcpp::shutdown();
  return 0;
}
