// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 事件标记节点 (A04+A05): 按键识别 → /button_event; 映射打点 → /annotation。
// GPIO 由 HAL 注入; 此处提供一个 /raw_button (button_id, 1=按下/0=释放) 订阅入口。
#include <memory>
#include <string>

#include "rclcpp/rclcpp.hpp"

#include "edge_agent_msgs/msg/annotation.hpp"
#include "edge_agent_msgs/msg/button_event.hpp"
#include "edge_agent_msgs/msg/clock_sync.hpp"
#include "event_marker/annotation_builder.hpp"
#include "event_marker/button_recognizer.hpp"

namespace event_marker {

class EventMarkerNode : public rclcpp::Node {
 public:
  EventMarkerNode()
      : rclcpp::Node("event_marker"),
        recognizer_(static_cast<uint64_t>(
            declare_parameter<double>("long_press_s", 0.8) * 1e9)) {
    session_id_ = declare_parameter<std::string>("session_id", "");

    // 默认: 确认键(id=2)短按 = 打点 "mark"。
    annotations_.set_label(2, edge_agent_msgs::msg::ButtonEvent::EVENT_SHORT_PRESS, "mark");

    button_pub_ = create_publisher<edge_agent_msgs::msg::ButtonEvent>("/button_event", 10);
    annot_pub_ = create_publisher<edge_agent_msgs::msg::Annotation>("/annotation", 10);
    clock_sub_ = create_subscription<edge_agent_msgs::msg::ClockSync>(
        "/clock/sync", 10, [this](const edge_agent_msgs::msg::ClockSync& m) {
          grtc_ts_ns_ = m.grtc_ts_ns;
        });
    RCLCPP_INFO(get_logger(), "event_marker 启动");
  }

  /// 供测试/驱动调用: 注入一次原始按键跳变。
  void feed(uint8_t button_id, bool pressed, uint64_t ts_ns) {
    if (pressed) {
      recognizer_.on_press(button_id, ts_ns);
      return;
    }
    for (const auto& ev : recognizer_.on_release(button_id, ts_ns)) {
      edge_agent_msgs::msg::ButtonEvent be;
      be.button_id = ev.button_id;
      be.event_type = static_cast<uint8_t>(ev.type);
      be.ts = ev.ts_ns;
      button_pub_->publish(be);

      AnnotationData a;
      if (annotations_.from_button(be.button_id, be.event_type, ev.ts_ns,
                                   session_id_, "operator", &a)) {
        edge_agent_msgs::msg::Annotation am;
        am.session_id = a.session_id;
        am.ts_ns = a.ts_ns;
        am.label = a.label;
        am.confidence = a.confidence;
        am.annotator_id = a.annotator_id;
        annot_pub_->publish(am);
      }
    }
  }

 private:
  ButtonRecognizer recognizer_;
  AnnotationBuilder annotations_;
  std::string session_id_;
  uint64_t grtc_ts_ns_ = 0;
  rclcpp::Publisher<edge_agent_msgs::msg::ButtonEvent>::SharedPtr button_pub_;
  rclcpp::Publisher<edge_agent_msgs::msg::Annotation>::SharedPtr annot_pub_;
  rclcpp::Subscription<edge_agent_msgs::msg::ClockSync>::SharedPtr clock_sub_;
};

}  // namespace event_marker

int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<event_marker::EventMarkerNode>());
  rclcpp::shutdown();
  return 0;
}
