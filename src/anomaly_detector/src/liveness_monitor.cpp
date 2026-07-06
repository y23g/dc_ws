// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "anomaly_detector/liveness_monitor.hpp"

namespace anomaly_detector {

void LivenessMonitor::watch(const std::string& name, int64_t timeout_ns,
                            int64_t now_ns) {
  Entry e;
  e.timeout_ns = timeout_ns;
  e.last_ns = now_ns;
  e.timed_out = false;
  entries_[name] = e;
}

void LivenessMonitor::heartbeat(const std::string& name, int64_t now_ns) {
  auto it = entries_.find(name);
  if (it == entries_.end()) return;
  it->second.last_ns = now_ns;
}

std::vector<LivenessEvent> LivenessMonitor::check(int64_t now_ns) {
  std::vector<LivenessEvent> events;
  for (auto& kv : entries_) {
    Entry& e = kv.second;
    const bool over = (now_ns - e.last_ns) > e.timeout_ns;
    if (over && !e.timed_out) {
      e.timed_out = true;
      events.push_back({kv.first, true, false});
    } else if (!over && e.timed_out) {
      e.timed_out = false;
      events.push_back({kv.first, false, true});
    }
  }
  return events;
}

bool LivenessMonitor::is_alive(const std::string& name) const {
  auto it = entries_.find(name);
  if (it == entries_.end()) return false;
  return !it->second.timed_out;
}

}  // namespace anomaly_detector
