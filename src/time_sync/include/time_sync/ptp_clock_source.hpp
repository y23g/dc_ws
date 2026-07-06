// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// PTP 时钟源 (S01): 解析 linuxptp `pmc` 输出获取 master_offset。
// 需现场 ptp4l + phc2sys 运行 (眼镜为 Master); 未就绪则 valid=false。
#ifndef TIME_SYNC__PTP_CLOCK_SOURCE_HPP_
#define TIME_SYNC__PTP_CLOCK_SOURCE_HPP_

#include <string>

#include "time_sync/clock_source.hpp"

namespace time_sync {

class PtpClockSource : public ClockSource {
 public:
  /// pmc_command: 取 TIME_STATUS_NP 的命令 (可注入以便测试解析)。
  explicit PtpClockSource(uint8_t master_id,
                          std::string pmc_command =
                              "pmc -u -b 0 'GET TIME_STATUS_NP' 2>/dev/null");

  ClockSample sample() override;
  std::string name() const override { return "ptp"; }

  /// 解析 pmc 输出中的 master_offset (ns); 失败返回 false。
  static bool parse_offset(const std::string& pmc_output, int64_t* offset_ns);

 private:
  uint8_t master_id_;
  std::string pmc_command_;
};

}  // namespace time_sync

#endif  // TIME_SYNC__PTP_CLOCK_SOURCE_HPP_
