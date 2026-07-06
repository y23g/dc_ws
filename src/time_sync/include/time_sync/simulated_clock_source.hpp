// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 模拟时钟源 (S01): 开发/CI 用, 无 PTP 硬件时产生可控偏差。
#ifndef TIME_SYNC__SIMULATED_CLOCK_SOURCE_HPP_
#define TIME_SYNC__SIMULATED_CLOCK_SOURCE_HPP_

#include <cstdint>
#include <string>

#include "time_sync/clock_source.hpp"

namespace time_sync {

class SimulatedClockSource : public ClockSource {
 public:
  SimulatedClockSource(uint8_t master_id, int64_t base_offset_ns,
                       int32_t drift_ppm);

  ClockSample sample() override;
  std::string name() const override { return "simulated"; }

  /// 强制设置当前偏移 (测试注入失步)。
  void set_offset(int64_t offset_ns) { base_offset_ns_ = offset_ns; }

 private:
  uint8_t master_id_;
  int64_t base_offset_ns_;
  int32_t drift_ppm_;
  uint64_t tick_ = 0;
};

}  // namespace time_sync

#endif  // TIME_SYNC__SIMULATED_CLOCK_SOURCE_HPP_
