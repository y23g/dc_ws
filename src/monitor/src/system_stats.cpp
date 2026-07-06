// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "monitor/system_stats.hpp"

#include <sys/statvfs.h>

#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace monitor {

bool parse_proc_stat(const std::string& content, CpuTimes* out) {
  if (out == nullptr) return false;
  std::istringstream iss(content);
  std::string cpu_label;
  iss >> cpu_label;
  if (cpu_label != "cpu") return false;
  // 字段: user nice system idle iowait irq softirq steal guest guest_nice
  std::vector<uint64_t> v;
  uint64_t x = 0;
  while (iss >> x) v.push_back(x);
  if (v.size() < 4) return false;

  uint64_t total = 0;
  for (uint64_t f : v) total += f;
  const uint64_t idle = v[3] + (v.size() > 4 ? v[4] : 0);  // idle + iowait
  out->idle = idle;
  out->total = total;
  return true;
}

double cpu_pct(const CpuTimes& prev, const CpuTimes& cur) {
  const uint64_t dt = cur.total - prev.total;
  const uint64_t di = cur.idle - prev.idle;
  if (dt == 0 || cur.total < prev.total) return 0.0;
  const double busy = static_cast<double>(dt - di);
  return 100.0 * busy / static_cast<double>(dt);
}

bool parse_meminfo(const std::string& content, double* mem_pct) {
  if (mem_pct == nullptr) return false;
  std::istringstream iss(content);
  std::string line;
  double total = 0, avail = 0;
  bool has_total = false, has_avail = false;
  while (std::getline(iss, line)) {
    std::istringstream ls(line);
    std::string key;
    double val = 0;
    ls >> key >> val;
    if (key == "MemTotal:") {
      total = val;
      has_total = true;
    } else if (key == "MemAvailable:") {
      avail = val;
      has_avail = true;
    }
  }
  if (!has_total || !has_avail || total <= 0) return false;
  *mem_pct = 100.0 * (1.0 - avail / total);
  return true;
}

double disk_free_gb(const std::string& path) {
  struct statvfs vfs {};
  if (statvfs(path.c_str(), &vfs) != 0) return -1.0;
  const double free_bytes =
      static_cast<double>(vfs.f_bavail) * static_cast<double>(vfs.f_frsize);
  return free_bytes / (1024.0 * 1024.0 * 1024.0);
}

namespace {
std::string read_file(const std::string& path) {
  std::ifstream f(path);
  std::ostringstream ss;
  ss << f.rdbuf();
  return ss.str();
}
}  // namespace

SystemStatsCollector::SystemStatsCollector(std::string storage_path)
    : storage_path_(std::move(storage_path)) {}

SystemSnapshot SystemStatsCollector::sample() {
  SystemSnapshot snap;

  CpuTimes cur{};
  if (parse_proc_stat(read_file("/proc/stat"), &cur)) {
    if (has_prev_) {
      snap.cpu_pct = static_cast<uint8_t>(cpu_pct(prev_, cur) + 0.5);
    }
    prev_ = cur;
    has_prev_ = true;
  }

  double mem = 0;
  if (parse_meminfo(read_file("/proc/meminfo"), &mem)) {
    snap.mem_pct = static_cast<uint8_t>(mem + 0.5);
  }

  snap.storage_free_gb = disk_free_gb(storage_path_);
  snap.valid = true;
  return snap;
}

}  // namespace monitor
