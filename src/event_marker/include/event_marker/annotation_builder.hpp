// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 事件打点 (A04): 按键/手动事件 → Annotation (含 GRTC 对齐时间戳)。
#ifndef EVENT_MARKER__ANNOTATION_BUILDER_HPP_
#define EVENT_MARKER__ANNOTATION_BUILDER_HPP_

#include <cstdint>
#include <map>
#include <string>

namespace event_marker {

struct AnnotationData {
  std::string session_id;
  uint64_t ts_ns = 0;
  std::string label;
  float confidence = 1.0F;
  std::string annotator_id;
};

class AnnotationBuilder {
 public:
  /// 配置 (button_id, event_type) → 标签 的映射。
  void set_label(uint8_t button_id, uint8_t event_type, const std::string& label);

  /// 由按键事件构建打点; 无映射返回 false。
  bool from_button(uint8_t button_id, uint8_t event_type, uint64_t ts_ns,
                   const std::string& session_id, const std::string& annotator,
                   AnnotationData* out) const;

  /// 手动/语音触发打点。
  AnnotationData manual(const std::string& session_id, const std::string& label,
                        uint64_t ts_ns, const std::string& annotator) const;

 private:
  static uint16_t key(uint8_t button_id, uint8_t event_type) {
    return static_cast<uint16_t>(button_id) << 8 | event_type;
  }
  std::map<uint16_t, std::string> labels_;
};

}  // namespace event_marker

#endif  // EVENT_MARKER__ANNOTATION_BUILDER_HPP_
