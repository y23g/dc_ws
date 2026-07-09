// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <chrono>
#include <cstdlib>
#include <memory>
#include <string>
#include <thread>

#include "edge_agent_msgs/msg/button_event.hpp"
#include "edge_agent_msgs/msg/session_state.hpp"
#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/string.hpp"

namespace event_marker {

namespace {

constexpr const char* kStartScript = "/home/rpdzkj/run_full_flow.sh";
constexpr const char* kStopScript = "/home/rpdzkj/stop_full_flow.sh";

enum class FlowMode {
  kIdle,
  kStarting,
  kRunning,
  kDone,
  kCleaning,
};

const char* ToString(FlowMode mode) {
  switch (mode) {
    case FlowMode::kIdle:
      return "HOME";
    case FlowMode::kStarting:
      return "STARTING";
    case FlowMode::kRunning:
      return "RUNNING";
    case FlowMode::kDone:
      return "DONE";
    case FlowMode::kCleaning:
      return "CLEANING";
  }
  return "HOME";
}

bool CommandOk(const std::string& command) {
  return std::system(command.c_str()) == 0;
}

bool HasFlowProcesses() {
  return CommandOk(
      "pgrep -f '[r]os2 bag record|[z]w101_verify_node|[s]elf_test_node|"
      "[s]ession_manager_node|[t]ime_sync_node|"
      "[f]ake_glove_node|[f]ake_glasses_node|[f]ake_band_node|"
      "[e]vent_marker_node' >/dev/null 2>&1");
}

}  // namespace

class FlowControlNode : public rclcpp::Node {
 public:
  FlowControlNode() : Node("flow_control") {
    flow_pub_ = create_publisher<std_msgs::msg::String>(
        "/flow/state", rclcpp::QoS(1).transient_local().reliable());
    button_sub_ = create_subscription<edge_agent_msgs::msg::ButtonEvent>(
        "/button_event", 10,
        [this](const edge_agent_msgs::msg::ButtonEvent& event) {
          OnButton(event);
        });
    session_sub_ = create_subscription<edge_agent_msgs::msg::SessionState>(
        "/session/state", 10,
        [this](const edge_agent_msgs::msg::SessionState& state) {
          OnSessionState(state);
        });

    mode_ = HasFlowProcesses() ? FlowMode::kRunning : FlowMode::kIdle;
    publish_timer_ = create_wall_timer(std::chrono::seconds(1), [this] {
      PublishFlowState();
      publish_timer_->cancel();
    });
    RCLCPP_INFO(get_logger(), "flow_control started, mode=%s", ToString(mode_));
  }

 private:
  void PublishFlowState() {
    std_msgs::msg::String msg;
    msg.data = ToString(mode_);
    flow_pub_->publish(msg);
    RCLCPP_INFO(get_logger(), "publish /flow/state=%s", msg.data.c_str());
  }

  void SetMode(FlowMode mode) {
    if (mode_ == mode) {
      PublishFlowState();
      return;
    }
    mode_ = mode;
    PublishFlowState();
  }

  void OnButton(const edge_agent_msgs::msg::ButtonEvent& event) {
    if (event.button_id != 1 || event.event_type != 1) {
      return;
    }

    if (mode_ == FlowMode::kIdle) {
      StartFlow();
    } else if (mode_ == FlowMode::kDone) {
      StopFlow();
    } else {
      RCLCPP_INFO(get_logger(), "K1 LONG ignored while flow_state=%s",
                  ToString(mode_));
    }
  }

  void OnSessionState(const edge_agent_msgs::msg::SessionState& state) {
    using edge_agent_msgs::msg::SessionState;
    if (state.state == SessionState::STATE_STOPPING) {
      SetMode(FlowMode::kDone);
      return;
    }
    if (mode_ == FlowMode::kStarting &&
        (state.state == SessionState::STATE_INIT ||
         state.state == SessionState::STATE_READY ||
         state.state == SessionState::STATE_RECORDING)) {
      SetMode(FlowMode::kRunning);
    }
  }

  void StartFlow() {
    if (HasFlowProcesses()) {
      RCLCPP_WARN(get_logger(), "K1 LONG start ignored: flow processes already exist");
      SetMode(FlowMode::kRunning);
      return;
    }

    SetMode(FlowMode::kStarting);
    const std::string command = std::string("nohup bash ") + kStartScript +
                                " >> /tmp/log_run_full_flow.log 2>&1 &";
    const int rc = std::system(command.c_str());
    if (rc != 0) {
      RCLCPP_ERROR(get_logger(), "failed to launch %s, rc=%d", kStartScript, rc);
      SetMode(FlowMode::kIdle);
      return;
    }
    RCLCPP_INFO(get_logger(), "K1 LONG -> start full flow");
  }

  void StopFlow() {
    SetMode(FlowMode::kCleaning);
    std::thread([this] {
      const std::string command = std::string("bash ") + kStopScript +
                                  " >> /tmp/log_stop_full_flow.log 2>&1";
      const int rc = std::system(command.c_str());
      if (rc != 0) {
        RCLCPP_ERROR(get_logger(), "stop flow failed via %s, rc=%d",
                     kStopScript, rc);
      }
      RCLCPP_INFO(get_logger(), "K1 LONG -> stop full flow, return HOME");
      SetMode(FlowMode::kIdle);
    }).detach();
  }

  FlowMode mode_ = FlowMode::kIdle;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr flow_pub_;
  rclcpp::Subscription<edge_agent_msgs::msg::ButtonEvent>::SharedPtr button_sub_;
  rclcpp::Subscription<edge_agent_msgs::msg::SessionState>::SharedPtr session_sub_;
  rclcpp::TimerBase::SharedPtr publish_timer_;
};

}  // namespace event_marker

int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<event_marker::FlowControlNode>());
  rclcpp::shutdown();
  return 0;
}
