// Copyright 2026 Zing1 Kit Project.
// K4 = gpio-78 (内部上拉, 接GND) 短按开关屏
// K3 = gpio-79 (内部上拉, 接GND) 短按暂停/恢复
#include <chrono>
#include <cstdint>
#include <fstream>
#include <memory>
#include <string>
#include <vector>
#include "rclcpp/rclcpp.hpp"
#include "edge_agent_msgs/msg/button_event.hpp"
#include "event_marker/button_recognizer.hpp"

namespace event_marker {

class SysfsReader {
public:
  explicit SysfsReader(int g) : gpio_(g) {
    std::ofstream("/sys/class/gpio/export") << gpio_;
    std::ofstream("/sys/class/gpio/gpio" + std::to_string(gpio_) + "/direction") << "in";
    path_ = "/sys/class/gpio/gpio" + std::to_string(gpio_) + "/value";
  }
  ~SysfsReader() { std::ofstream("/sys/class/gpio/unexport") << gpio_; }
  int Read() { std::ifstream f(path_); int v = -1; f >> v; return v; }
private:
  int gpio_;
  std::string path_;
};

struct Pin {
  int gpio;
  uint8_t id;
  int last = 1;
  SysfsReader* r;
};

class ButtonNode : public rclcpp::Node {
public:
  ButtonNode() : Node("button_input") {
    double long_s = declare_parameter<double>("long_press_s", 3.0);
    rec_ = std::make_unique<ButtonRecognizer>(static_cast<uint64_t>(long_s * 1e9));

    auto add = [&](int gpio, uint8_t id) {
      readers_.push_back(std::make_unique<SysfsReader>(gpio));
      Pin p; p.gpio = gpio; p.id = id; p.r = readers_.back().get(); p.last = p.r->Read();
      RCLCPP_INFO(get_logger(), "gpio-%d id=%u init=%d", gpio, id, p.last);
      pins_.push_back(p);
    };
    add(77, 4); // K4
    add(77, 3); // K3

    pub_ = create_publisher<edge_agent_msgs::msg::ButtonEvent>("/button_event", 10);
    timer_ = create_wall_timer(std::chrono::milliseconds(50), [this]{ tick(); });
  }

private:
  void tick() {
    uint64_t ts = static_cast<uint64_t>(now().nanoseconds());
    for (auto& p : pins_) {
      int v = p.r->Read(); if (v < 0) continue;
      bool down = (v == 0);
      bool was = (p.last == 0);
      p.last = v;
      if (down == was) continue;
      if (down) rec_->on_press(p.id, ts);
      else for (auto& e : rec_->on_release(p.id, ts)) {
        edge_agent_msgs::msg::ButtonEvent m;
        m.button_id = e.button_id; m.event_type = static_cast<uint8_t>(e.type); m.ts = e.ts_ns;
        pub_->publish(m);
        RCLCPP_INFO(get_logger(), "K%d %s", e.button_id, e.type==EventType::kShort?"SHORT":"LONG");
      }
    }
  }

  std::unique_ptr<ButtonRecognizer> rec_;
  rclcpp::Publisher<edge_agent_msgs::msg::ButtonEvent>::SharedPtr pub_;
  rclcpp::TimerBase::SharedPtr timer_;
  std::vector<Pin> pins_;
  std::vector<std::unique_ptr<SysfsReader>> readers_;
};

} // namespace event_marker

int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<event_marker::ButtonNode>());
  rclcpp::shutdown();
  return 0;
}
