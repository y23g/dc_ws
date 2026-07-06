// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "time_sync/simulated_clock_source.hpp"

#include <chrono>

namespace time_sync {

SimulatedClockSource::SimulatedClockSource(uint8_t master_id,
                                           int64_t base_offset_ns,
                                           int32_t drift_ppm)
    : master_id_(master_id),
      base_offset_ns_(base_offset_ns),
      drift_ppm_(drift_ppm) {}

ClockSample SimulatedClockSource::sample() {
  ClockSample s;
  s.master_id = master_id_;
  s.grtc_ts_ns = static_cast<uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(
          std::chrono::steady_clock::now().time_since_epoch())
          .count());
  // 在基准偏移上叠加 ±100ns 的确定性抖动, 模拟真实波动。
  const int64_t wander = static_cast<int64_t>(tick_ % 201) - 100;
  s.offset_ns = base_offset_ns_ + wander;
  s.drift_ppm = drift_ppm_;
  s.valid = true;
  ++tick_;
  return s;
}

}  // namespace time_sync
