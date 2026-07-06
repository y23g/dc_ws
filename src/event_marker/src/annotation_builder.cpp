// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "event_marker/annotation_builder.hpp"

namespace event_marker {

void AnnotationBuilder::set_label(uint8_t button_id, uint8_t event_type,
                                  const std::string& label) {
  labels_[key(button_id, event_type)] = label;
}

bool AnnotationBuilder::from_button(uint8_t button_id, uint8_t event_type,
                                    uint64_t ts_ns, const std::string& session_id,
                                    const std::string& annotator,
                                    AnnotationData* out) const {
  auto it = labels_.find(key(button_id, event_type));
  if (it == labels_.end() || out == nullptr) return false;
  out->session_id = session_id;
  out->ts_ns = ts_ns;
  out->label = it->second;
  out->confidence = 1.0F;
  out->annotator_id = annotator;
  return true;
}

AnnotationData AnnotationBuilder::manual(const std::string& session_id,
                                         const std::string& label,
                                         uint64_t ts_ns,
                                         const std::string& annotator) const {
  AnnotationData a;
  a.session_id = session_id;
  a.ts_ns = ts_ns;
  a.label = label;
  a.confidence = 1.0F;
  a.annotator_id = annotator;
  return a;
}

}  // namespace event_marker
