// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "event_marker/button_recognizer.hpp"

namespace event_marker {

ButtonRecognizer::ButtonRecognizer(uint64_t long_press_ns, uint64_t)
    : long_press_ns_(long_press_ns) {}

void ButtonRecognizer::on_press(uint8_t button_id, uint64_t ts_ns) {
  // 若已有其他键被按住, 则本次及所有在按的键都标记为组合。
  const bool others_held = !pressed_.empty();
  if (others_held) {
    for (auto& kv : pressed_) kv.second.combo = true;
  }
  PressState st;
  st.press_ts = ts_ns;
  st.combo = others_held;
  pressed_[button_id] = st;
}

std::vector<ButtonOut> ButtonRecognizer::on_release(uint8_t button_id,
                                                    uint64_t ts_ns) {
  auto it = pressed_.find(button_id);
  if (it == pressed_.end()) return {};  // 未记录按压, 忽略

  ButtonOut out;
  out.button_id = button_id;
  out.ts_ns = ts_ns;
  if (it->second.combo) {
    out.type = EventType::kCombo;
  } else {
    const uint64_t dur =
        (ts_ns >= it->second.press_ts) ? ts_ns - it->second.press_ts : 0;
    out.type = (dur >= long_press_ns_) ? EventType::kLong : EventType::kShort;
  }
  pressed_.erase(it);
  return {out};
}

}  // namespace event_marker
