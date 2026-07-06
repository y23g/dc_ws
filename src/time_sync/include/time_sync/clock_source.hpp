// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 时钟源抽象 (S01): 屏蔽 PTP 硬件与模拟实现。
#ifndef TIME_SYNC__CLOCK_SOURCE_HPP_
#define TIME_SYNC__CLOCK_SOURCE_HPP_

#include <cstdint>
#include <string>

namespace time_sync {

/// 一次时钟采样。
struct ClockSample {
  uint8_t master_id = 0;      ///< 主节点编号 (GLASSES 为 GRTC 主时钟)
  uint64_t grtc_ts_ns = 0;    ///< 当前 GRTC 时间戳
  int64_t offset_ns = 0;      ///< 相对主时钟偏移
  int32_t drift_ppm = 0;      ///< 时钟漂移
  bool valid = false;         ///< 采样是否有效 (PTP 未就绪则 false)
};

class ClockSource {
 public:
  virtual ~ClockSource() = default;

  /// 采集一次当前时钟状态。
  virtual ClockSample sample() = 0;

  /// 源名称, 用于日志。
  virtual std::string name() const = 0;
};

}  // namespace time_sync

#endif  // TIME_SYNC__CLOCK_SOURCE_HPP_
