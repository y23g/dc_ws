// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 存活监控 (S04): 多设备/话题心跳超时检测, 产生掉线/恢复边沿。
#ifndef ANOMALY_DETECTOR__LIVENESS_MONITOR_HPP_
#define ANOMALY_DETECTOR__LIVENESS_MONITOR_HPP_

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace anomaly_detector {

struct LivenessEvent {
  std::string name;
  bool timed_out = false;   ///< 由存活→掉线
  bool recovered = false;   ///< 由掉线→恢复
};

/// 注入 now_ns, 不依赖系统时钟, 便于测试。
class LivenessMonitor {
 public:
  /// 登记一个被监控实体; last_seen 初始化为 now。
  void watch(const std::string& name, int64_t timeout_ns, int64_t now_ns);

  /// 收到一次心跳/数据。
  void heartbeat(const std::string& name, int64_t now_ns);

  /// 检查所有实体, 返回自上次以来的状态翻转事件。
  std::vector<LivenessEvent> check(int64_t now_ns);

  bool is_alive(const std::string& name) const;
  size_t size() const { return entries_.size(); }

 private:
  struct Entry {
    int64_t timeout_ns = 0;
    int64_t last_ns = 0;
    bool timed_out = false;
  };
  std::unordered_map<std::string, Entry> entries_;
};

}  // namespace anomaly_detector

#endif  // ANOMALY_DETECTOR__LIVENESS_MONITOR_HPP_
