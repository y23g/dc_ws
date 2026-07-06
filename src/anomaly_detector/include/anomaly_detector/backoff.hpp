// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 指数退避 (S04): 自动重连重试间隔。
#ifndef ANOMALY_DETECTOR__BACKOFF_HPP_
#define ANOMALY_DETECTOR__BACKOFF_HPP_

#include <cstdint>

namespace anomaly_detector {

class ExponentialBackoff {
 public:
  ExponentialBackoff(int64_t base_ms, int64_t max_ms, double factor = 2.0);

  /// 返回当前间隔, 然后按 factor 增大 (上限 max)。
  int64_t next_ms();
  void reset();
  int64_t current_ms() const { return cur_ms_; }

 private:
  int64_t base_ms_;
  int64_t max_ms_;
  double factor_;
  int64_t cur_ms_;
};

}  // namespace anomaly_detector

#endif  // ANOMALY_DETECTOR__BACKOFF_HPP_
