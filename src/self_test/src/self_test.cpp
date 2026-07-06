// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "self_test/self_test.hpp"

#include <chrono>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <vector>

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <utility>

namespace self_test {

bool SelfTestReport::all_passed() const {
  for (const auto& it : items) {
    if (!it.result.passed) return false;
  }
  return true;
}

bool SelfTestReport::has_critical_failure() const {
  for (const auto& it : items) {
    if (!it.result.passed && it.severity == Severity::kCritical) return true;
  }
  return false;
}

size_t SelfTestReport::passed_count() const {
  size_t n = 0;
  for (const auto& it : items) {
    if (it.result.passed) ++n;
  }
  return n;
}

size_t SelfTestReport::failed_count() const {
  return items.size() - passed_count();
}

void SelfTest::add(CheckItem item) { items_.push_back(std::move(item)); }

SelfTestReport SelfTest::run() const {
  // 三阶段顺序: 硬件 → 驱动 → 服务。
  std::vector<const CheckItem*> ordered;
  ordered.reserve(items_.size());
  for (Category phase : {Category::kHardware, Category::kDriver, Category::kService}) {
    for (const auto& it : items_) {
      if (it.category == phase) ordered.push_back(&it);
    }
  }

  SelfTestReport report;
  for (const CheckItem* it : ordered) {
    CheckResult res = it->fn ? it->fn() : CheckResult::fail("no check fn");
    report.items.push_back({it->name, it->category, it->severity, std::move(res)});
  }
  return report;
}

CheckFn check_path_exists(std::string path) {
  return [path]() -> CheckResult {
    struct stat st {};
    if (::stat(path.c_str(), &st) == 0) return CheckResult::ok(path + " 存在");
    return CheckResult::fail(path + " 不存在");
  };
}

CheckFn check_min_free_gb(std::string path, double min_gb) {
  return [path, min_gb]() -> CheckResult {
    struct statvfs vfs {};
    if (::statvfs(path.c_str(), &vfs) != 0) {
      return CheckResult::fail(path + " 无法获取空间");
    }
    const double free_gb = static_cast<double>(vfs.f_bavail) *
                           static_cast<double>(vfs.f_frsize) /
                           (1024.0 * 1024.0 * 1024.0);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.1f/%.1fGB", free_gb, min_gb);
    if (free_gb >= min_gb) return CheckResult::ok(std::string("剩余 ") + buf);
    return CheckResult::fail(std::string("空间不足 ") + buf);
  };
}

CheckFn check_writable(std::string path) {
  return [path]() -> CheckResult {
    const std::string probe = path + "/.selftest_probe";
    std::ofstream f(probe);
    if (!f) return CheckResult::fail(path + " 不可写");
    f << "ok";
    f.close();
    ::remove(probe.c_str());
    return CheckResult::ok(path + " 可写");
  };
}

CheckFn check_io_speed(std::string path, double min_mbps) {
  return [path, min_mbps]() -> CheckResult {
    // 写 1 MB 文件测吞吐
    const std::string probe = path + "/.selftest_io";
    std::ofstream f(probe, std::ios::binary);
    if (!f) return CheckResult::fail(path + " 不可写");
    constexpr size_t kBlock = 64 * 1024;
    std::vector<char> buf(kBlock, 0x5A);
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 16; ++i) f.write(buf.data(), kBlock);
    f.flush();
    f.close();
    const auto t1 = std::chrono::steady_clock::now();
    const double sec = std::chrono::duration<double>(t1 - t0).count();
    const double mbps = 1.0 / sec;  // 1 MB / sec
    ::remove(probe.c_str());
    char detail[64];
    if (mbps >= min_mbps) {
      std::snprintf(detail, sizeof(detail), "IO %.1f MB/s (>=%.1f)", mbps, min_mbps);
      return CheckResult::ok(detail);
    }
    std::snprintf(detail, sizeof(detail), "IO %.1f MB/s (<%.1f)", mbps, min_mbps);
    return CheckResult::fail(detail);
  };
}

CheckFn check_ros_clock_alive() {
  return []() -> CheckResult {
    // 通过检查系统时钟是否在合理范围来判断 ROS 节点是否能正常运行
    // （如果系统时钟异常，ROS 节点 publish/subscribe 都会有问题）
    const auto now = std::chrono::system_clock::now();
    const auto since_epoch = now.time_since_epoch();
    const auto secs = std::chrono::duration_cast<std::chrono::seconds>(since_epoch).count();
    // 2020-01-01 ~ 2050-01-01
    if (secs > 1577836800LL && secs < 2524608000LL) {
      char buf[64];
      std::snprintf(buf, sizeof(buf), "系统时钟 OK (%lds)", secs);
      return CheckResult::ok(buf);
    }
    return CheckResult::fail("系统时钟异常");
  };
}

const char* to_string(Category c) {
  switch (c) {
    case Category::kHardware: return "HARDWARE";
    case Category::kDriver: return "DRIVER";
    case Category::kService: return "SERVICE";
  }
  return "UNKNOWN";
}

}  // namespace self_test
