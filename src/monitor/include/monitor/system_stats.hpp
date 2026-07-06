// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 系统资源采集 (S11): CPU/内存/存储快照。
#ifndef MONITOR__SYSTEM_STATS_HPP_
#define MONITOR__SYSTEM_STATS_HPP_

#include <cstdint>
#include <string>

namespace monitor {

/// /proc/stat 聚合 CPU 时间。
struct CpuTimes {
  uint64_t idle = 0;
  uint64_t total = 0;
};

/// 解析 /proc/stat 首行 "cpu ..." 累计时间。
bool parse_proc_stat(const std::string& content, CpuTimes* out);

/// 两次采样间 CPU 使用率 0~100; 间隔为 0 返回 0。
double cpu_pct(const CpuTimes& prev, const CpuTimes& cur);

/// 解析 /proc/meminfo, 输出已用内存百分比 0~100。
bool parse_meminfo(const std::string& content, double* mem_pct);

/// 指定路径所在文件系统的剩余空间 (GB); 失败返回 -1。
double disk_free_gb(const std::string& path);

struct SystemSnapshot {
  uint8_t cpu_pct = 0;
  uint8_t mem_pct = 0;
  double storage_free_gb = 0.0;
  bool valid = false;
};

/// 有状态采集器: 维护上次 CPU 时间以算增量。
class SystemStatsCollector {
 public:
  explicit SystemStatsCollector(std::string storage_path = "/");
  SystemSnapshot sample();

 private:
  std::string storage_path_;
  CpuTimes prev_{};
  bool has_prev_ = false;
};

}  // namespace monitor

#endif  // MONITOR__SYSTEM_STATS_HPP_
