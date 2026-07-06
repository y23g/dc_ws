// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 会话管理节点 (A01): CaptureSession Action Server 驱动 8 态 FSM。
#include <memory>
#include <string>
#include <thread>

#include "rclcpp/rclcpp.hpp"
#include "rclcpp_action/rclcpp_action.hpp"

#include "edge_agent_core/uuid.hpp"
#include "edge_agent_msgs/action/capture_session.hpp"
#include "edge_agent_msgs/msg/session_state.hpp"
#include "session_manager/session_fsm.hpp"

namespace session_manager {

using CaptureSession = edge_agent_msgs::action::CaptureSession;
using GoalHandle = rclcpp_action::ServerGoalHandle<CaptureSession>;

class SessionManagerNode : public rclcpp::Node {
 public:
  SessionManagerNode() : rclcpp::Node("session_manager") {
    state_pub_ = create_publisher<edge_agent_msgs::msg::SessionState>("/session/state", 10);
    action_server_ = rclcpp_action::create_server<CaptureSession>(
        this, "capture_session",
        [](const rclcpp_action::GoalUUID&, std::shared_ptr<const CaptureSession::Goal>) {
          return rclcpp_action::GoalResponse::ACCEPT_AND_EXECUTE;
        },
        [](const std::shared_ptr<GoalHandle>) {
          return rclcpp_action::CancelResponse::ACCEPT;
        },
        [this](const std::shared_ptr<GoalHandle> gh) {
          std::thread{[this, gh] { execute(gh); }}.detach();
        });
    RCLCPP_INFO(get_logger(), "session_manager 启动 (CaptureSession action)");
  }

 private:
  void publish_state(const SessionFsm& fsm, const std::string& sid,
                     const CaptureSession::Goal& goal) {
    edge_agent_msgs::msg::SessionState m;
    m.session_id = sid;
    m.state = fsm.to_msg();
    m.operator_id = goal.operator_id;
    m.scene = goal.scene;
    m.start_ts_ns = goal.start_ts_ns;
    state_pub_->publish(m);
  }

  void execute(const std::shared_ptr<GoalHandle> gh) {
    const auto goal = *gh->get_goal();
    const std::string sid = edge_agent_core::generate_uuid4();
    SessionFsm fsm;
    auto feedback = std::make_shared<CaptureSession::Feedback>();

    // IDLE → INIT → READY → RECORDING (标定由 A03 介入, 此处直通)。
    for (Event e : {Event::kInitialize, Event::kReady, Event::kStartRecord}) {
      fsm.on_event(e);
      publish_state(fsm, sid, goal);
    }

    uint32_t frames = 0;
    rclcpp::Rate rate(10);
    while (rclcpp::ok() && fsm.recording()) {
      if (gh->is_canceling()) {
        fsm.on_event(Event::kStop);
        publish_state(fsm, sid, goal);
        break;
      }
      feedback->state = fsm.to_msg();
      feedback->frames_recorded = ++frames;
      feedback->storage_free_gb = 0.0F;
      gh->publish_feedback(feedback);
      rate.sleep();
    }

    fsm.on_event(Event::kStopped);
    publish_state(fsm, sid, goal);

    auto result = std::make_shared<CaptureSession::Result>();
    result->session_id = sid;
    result->frames_total = frames;
    result->frames_dropped = 0;
    result->quality_score = -1.0F;
    if (gh->is_canceling()) {
      gh->canceled(result);
    } else {
      gh->succeed(result);
    }
  }

  rclcpp::Publisher<edge_agent_msgs::msg::SessionState>::SharedPtr state_pub_;
  rclcpp_action::Server<CaptureSession>::SharedPtr action_server_;
};

}  // namespace session_manager

int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<session_manager::SessionManagerNode>());
  rclcpp::shutdown();
  return 0;
}
