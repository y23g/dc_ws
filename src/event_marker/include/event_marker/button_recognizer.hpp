// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 按键识别 (A05): 原始按压/释放 → 短按/长按/组合键。
#ifndef EVENT_MARKER__BUTTON_RECOGNIZER_HPP_
#define EVENT_MARKER__BUTTON_RECOGNIZER_HPP_

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace event_marker {

// 值对齐 edge_agent_msgs/ButtonEvent 常量。
enum class EventType : uint8_t { kShort = 0, kLong = 1, kCombo = 2 };

struct ButtonOut {
  uint8_t button_id = 0;
  EventType type = EventType::kShort;
  uint64_t ts_ns = 0;
};

/// 纯逻辑: 注入按压/释放事件 (含 GRTC 时间戳), 输出识别结果。
class ButtonRecognizer {
 public:
  ButtonRecognizer(uint64_t long_press_ns, uint64_t /*combo_window_ns*/ = 0);

  void on_press(uint8_t button_id, uint64_t ts_ns);
  /// 释放时判定; 返回该按键产生的识别事件 (0 或 1 个)。
  std::vector<ButtonOut> on_release(uint8_t button_id, uint64_t ts_ns);

 private:
  struct PressState {
    uint64_t press_ts = 0;
    bool combo = false;
  };
  uint64_t long_press_ns_;
  std::unordered_map<uint8_t, PressState> pressed_;
};

}  // namespace event_marker

#endif  // EVENT_MARKER__BUTTON_RECOGNIZER_HPP_
