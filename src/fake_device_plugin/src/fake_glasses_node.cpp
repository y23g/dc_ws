// 假眼镜: IMU ~1000Hz, 摄像头 ~30fps×2, 音频 ~47chunk/s
// 10ms 定时器: IMU 10帧 + 每 3 次发 1 帧摄像头 + 每 2 次发 1 chunk 音频
#include <chrono>
#include <cstdlib>
#include <cstdio>
#include <memory>
#include "edge_agent_msgs/msg/audio_data.hpp"
#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/string.hpp"

class FakeGlassesNode : public rclcpp::Node {
 public:
  FakeGlassesNode() : rclcpp::Node("fake_glasses") {
    imu_pub_   = create_publisher<std_msgs::msg::String>("/imu/glasses", 10);
    cam_l_pub_ = create_publisher<std_msgs::msg::String>("/camera/left", 10);
    cam_r_pub_ = create_publisher<std_msgs::msg::String>("/camera/right", 10);
    aud_pub_   = create_publisher<edge_agent_msgs::msg::AudioData>("/audio/glasses", 10);

    timer_ = create_wall_timer(std::chrono::milliseconds(10), [this]() {
      tick_++;
      for (int i = 0; i < 10; ++i) publish_imu();          // ~1000Hz
      if (tick_ % 3 == 0) { publish_cam_l(); publish_cam_r(); } // ~33Hz
      if (tick_ % 2 == 0) publish_audio();                  // ~50Hz
    });
    RCLCPP_INFO(get_logger(), "假眼镜: IMU~1000Hz 摄像头~33fps 音频~50Hz");
  }
 private:
  void publish_imu() {
    auto m = std_msgs::msg::String();
    char b[128]; std::snprintf(b, sizeof(b), "{\"seq\":%u}", imu_seq_++);
    m.data = b; imu_pub_->publish(m);
  }
  void publish_cam_l() {
    auto m = std_msgs::msg::String();
    char b[128]; std::snprintf(b, sizeof(b), "{\"cam\":\"left\",\"frm\":%u}", cam_seq_);
    m.data = b; cam_l_pub_->publish(m);
  }
  void publish_cam_r() {
    auto m = std_msgs::msg::String();
    char b[128]; std::snprintf(b, sizeof(b), "{\"cam\":\"right\",\"frm\":%u}", cam_seq_++);
    m.data = b; cam_r_pub_->publish(m);
  }
  void publish_audio() {
    edge_agent_msgs::msg::AudioData m;
    m.grtc_ts_ns = aud_seq_ * 21'333'333ULL;
    m.samples_per_channel = 1024; m.sample_rate = 48000; m.channels = 3;
    m.samples.resize(3072, 0.0f);
    aud_pub_->publish(m); aud_seq_++;
  }
  uint32_t tick_ = 0, imu_seq_ = 0, cam_seq_ = 0, aud_seq_ = 0;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr imu_pub_, cam_l_pub_, cam_r_pub_;
  rclcpp::Publisher<edge_agent_msgs::msg::AudioData>::SharedPtr aud_pub_;
  rclcpp::TimerBase::SharedPtr timer_;
};

int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<FakeGlassesNode>());
  rclcpp::shutdown();
}
