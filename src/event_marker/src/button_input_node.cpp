// Copyright 2026 Zing1 Kit Project.
// K1 = IO14/gpio505 = NCA9555 P1.4 (active low) toggles OLED.
// K2 = IO13/gpio504 = NCA9555 P1.3 (active low) starts/pauses capture.
#include <chrono>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <memory>
#include <string>
#include <sys/ioctl.h>
#include <unistd.h>
#include <vector>

#include <linux/i2c-dev.h>

#include "edge_agent_msgs/msg/button_event.hpp"
#include "event_marker/button_recognizer.hpp"
#include "rclcpp/rclcpp.hpp"

namespace event_marker {

namespace {
constexpr const char* kI2cDevice = "/dev/i2c-2";
constexpr int kNca9555Addr = 0x20;
constexpr uint8_t kInputPort1Reg = 0x01;
constexpr uint8_t kConfigPort1Reg = 0x07;
constexpr uint8_t kK1BitMask = 0x10;  // P1.4, IO14/gpio505.
constexpr uint8_t kK2BitMask = 0x08;  // P1.3, IO13/gpio504.
constexpr uint8_t kButtonMask = kK1BitMask | kK2BitMask;
constexpr uint8_t kK1ButtonId = 1;
constexpr uint8_t kK2ButtonId = 2;

struct ButtonConfig {
  uint8_t id;
  uint8_t mask;
  const char* label;
};

constexpr ButtonConfig kButtons[] = {
    {kK1ButtonId, kK1BitMask, "K1 IO14/gpio505 via NCA9555 P1.4"},
    {kK2ButtonId, kK2BitMask, "K2 IO13/gpio504 via NCA9555 P1.3"},
};
}  // namespace

class I2cButtonReader {
public:
  I2cButtonReader() {
    fd_ = open(kI2cDevice, O_RDWR | O_CLOEXEC);
    if (fd_ < 0) {
      error_ = std::string("open ") + kI2cDevice + " failed: " + std::strerror(errno);
      return;
    }
    if (ioctl(fd_, I2C_SLAVE_FORCE, kNca9555Addr) < 0) {
      error_ = std::string("I2C_SLAVE_FORCE 0x20 failed: ") + std::strerror(errno);
      close(fd_);
      fd_ = -1;
      return;
    }

    uint8_t config = 0;
    if (ReadReg(kConfigPort1Reg, &config)) {
      WriteReg(kConfigPort1Reg, config | kButtonMask);
    }
  }

  ~I2cButtonReader() {
    if (fd_ >= 0) {
      close(fd_);
    }
  }

  int ReadPort1() const {
    uint8_t value = 0;
    if (!ReadReg(kInputPort1Reg, &value)) {
      return -1;
    }
    return value;
  }

  bool ok() const { return fd_ >= 0; }
  const std::string& error() const { return error_; }

private:
  bool ReadReg(uint8_t reg, uint8_t* value) const {
    if (fd_ < 0) {
      return false;
    }
    if (write(fd_, &reg, 1) != 1) {
      return false;
    }
    return read(fd_, value, 1) == 1;
  }

  bool WriteReg(uint8_t reg, uint8_t value) const {
    if (fd_ < 0) {
      return false;
    }
    uint8_t data[2] = {reg, value};
    return write(fd_, data, sizeof(data)) == static_cast<ssize_t>(sizeof(data));
  }

  int fd_ = -1;
  std::string error_;
};

class ButtonNode : public rclcpp::Node {
public:
  ButtonNode() : Node("button_input") {
    double long_s = declare_parameter<double>("long_press_s", 3.0);
    rec_ = std::make_unique<ButtonRecognizer>(static_cast<uint64_t>(long_s * 1e9));

    if (!reader_.ok()) {
      RCLCPP_ERROR(get_logger(), "K1/K2 NCA9555 reader unavailable: %s", reader_.error().c_str());
    }
    const int initial = reader_.ReadPort1();
    for (const auto& button : kButtons) {
      last_[button.id] = (initial < 0 || (initial & button.mask)) ? 1 : 0;
      RCLCPP_INFO(get_logger(), "%s listening, initial=%d",
                  button.label, last_[button.id]);
    }

    pub_ = create_publisher<edge_agent_msgs::msg::ButtonEvent>("/button_event", 10);
    timer_ = create_wall_timer(std::chrono::milliseconds(50), [this]{ tick(); });
  }

private:
  void tick() {
    const int port1 = reader_.ReadPort1();
    if (port1 < 0) {
      return;
    }

    for (const auto& button : kButtons) {
      const int v = (port1 & button.mask) ? 1 : 0;
      const bool down = (v == 0);
      const bool was = (last_[button.id] == 0);
      last_[button.id] = v;
      if (down == was) {
        continue;
      }

      const uint64_t ts = static_cast<uint64_t>(now().nanoseconds());
      if (down) {
        rec_->on_press(button.id, ts);
        continue;
      }

      for (auto& e : rec_->on_release(button.id, ts)) {
        edge_agent_msgs::msg::ButtonEvent m;
        m.button_id = e.button_id;
        m.event_type = static_cast<uint8_t>(e.type);
        m.ts = e.ts_ns;
        pub_->publish(m);
        RCLCPP_INFO(get_logger(), "K%d %s", e.button_id,
                    e.type == EventType::kShort ? "SHORT" : "LONG");
      }
    }
  }

  I2cButtonReader reader_;
  int last_[5] = {1, 1, 1, 1, 1};
  std::unique_ptr<ButtonRecognizer> rec_;
  rclcpp::Publisher<edge_agent_msgs::msg::ButtonEvent>::SharedPtr pub_;
  rclcpp::TimerBase::SharedPtr timer_;
};

}  // namespace event_marker

int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<event_marker::ButtonNode>());
  rclcpp::shutdown();
  return 0;
}
