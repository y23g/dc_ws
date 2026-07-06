// 假臂带: EMG 左臂+右臂 各 ~1000Hz (8通道)
// 10ms 定时器每边发 10 帧
#include <chrono>
#include <cstdlib>
#include <cstdio>
#include <memory>
#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/string.hpp"

class FakeBandNode : public rclcpp::Node {
 public:
  FakeBandNode() : rclcpp::Node("fake_band") {
    pub_l_ = create_publisher<std_msgs::msg::String>("/band/left/emg", 10);
    pub_r_ = create_publisher<std_msgs::msg::String>("/band/right/emg", 10);

    timer_ = create_wall_timer(std::chrono::milliseconds(10), [this]() {
      for (int i = 0; i < 10; ++i) {
        publish(pub_l_, "left", seq_);
        publish(pub_r_, "right", seq_++);
      }
    });
    RCLCPP_INFO(get_logger(), "假臂带: EMG 左右各 ~1000Hz");
  }
 private:
  void publish(rclcpp::Publisher<std_msgs::msg::String>::SharedPtr& p,
               const char* side, uint32_t seq) {
    auto m = std_msgs::msg::String();
    char b[256]; std::snprintf(b, sizeof(b), "{\"side\":\"%s\",\"seq\":%u}", side, seq);
    m.data = b; p->publish(m);
  }
  uint32_t seq_ = 0;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr pub_l_, pub_r_;
  rclcpp::TimerBase::SharedPtr timer_;
};

int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<FakeBandNode>());
  rclcpp::shutdown();
}
