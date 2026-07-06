// 假手套: ForceMatrix ~100Hz + FlexData ~200Hz
// 用 10ms 定时器各发 1 帧, 平均频率≈目标值, jitter 可以接受
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <memory>
#include "edge_agent_msgs/msg/flex_data.hpp"
#include "edge_agent_msgs/msg/force_matrix.hpp"
#include "rclcpp/rclcpp.hpp"

class FakeGloveNode : public rclcpp::Node {
 public:
  FakeGloveNode() : rclcpp::Node("fake_glove") {
    force_pub_ = create_publisher<edge_agent_msgs::msg::ForceMatrix>("/glove/force", 10);
    flex_pub_  = create_publisher<edge_agent_msgs::msg::FlexData>("/glove/flex", 10);

    // 10ms 定时器: 力觉每次 1 帧 = ~100Hz, 弯曲每次 2 帧 = ~200Hz
    timer_ = create_wall_timer(std::chrono::milliseconds(10), [this]() {
      publish_force();
      publish_flex();
      publish_flex();
    });

    RCLCPP_INFO(get_logger(), "假手套: 力觉~100Hz 弯曲~200Hz");
  }
 private:
  void publish_force() {
    edge_agent_msgs::msg::ForceMatrix m;
    m.seq = force_seq_++;
    for (size_t i = 0; i < 256; ++i)
      m.matrix[i] = static_cast<uint16_t>((std::rand() % 4000) + 50);
    force_pub_->publish(m);
  }
  void publish_flex() {
    edge_agent_msgs::msg::FlexData m;
    m.seq = flex_seq_++;
    for (size_t i = 0; i < 10; ++i)
      m.channels[i] = static_cast<uint16_t>((std::rand() % 2000) + 50);
    flex_pub_->publish(m);
  }
  uint32_t force_seq_ = 0, flex_seq_ = 0;
  rclcpp::Publisher<edge_agent_msgs::msg::ForceMatrix>::SharedPtr force_pub_;
  rclcpp::Publisher<edge_agent_msgs::msg::FlexData>::SharedPtr flex_pub_;
  rclcpp::TimerBase::SharedPtr timer_;
};

int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<FakeGloveNode>());
  rclcpp::shutdown();
}
