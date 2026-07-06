// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 同步偏差监控 (S01): 纯逻辑, 判定是否达标并产生告警边沿。
#ifndef TIME_SYNC__SYNC_MONITOR_HPP_
#define TIME_SYNC__SYNC_MONITOR_HPP_

#include <cstdint>

#include "time_sync/clock_source.hpp"

namespace time_sync {

/// 默认同步阈值 1ms (IF-07 精度要求 <1ms)。
constexpr int64_t kDefaultThresholdNs = 1'000'000;

struct SyncEvaluation {
  bool in_sync = false;       ///< |offset| < 阈值 且采样有效
  bool alert_raised = false;  ///< 本次由达标→失步 (上升沿)
  bool alert_cleared = false; ///< 本次由失步→恢复 (下降沿)
};

/// 带迟滞的失步监控: 仅在状态翻转时给出 raised/cleared, 避免告警刷屏。
class SyncMonitor {
 public:
  explicit SyncMonitor(int64_t threshold_ns = kDefaultThresholdNs);

  /// 输入一次采样, 返回判定与边沿事件。
  SyncEvaluation evaluate(const ClockSample& sample);

  bool in_alert() const { return in_alert_; }
  int64_t threshold_ns() const { return threshold_ns_; }

 private:
  int64_t threshold_ns_;
  bool in_alert_ = false;
};

}  // namespace time_sync

#endif  // TIME_SYNC__SYNC_MONITOR_HPP_
