// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 启动自检引擎 (S03): 三阶段 POST 硬件→驱动→服务。
#ifndef SELF_TEST__SELF_TEST_HPP_
#define SELF_TEST__SELF_TEST_HPP_

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace self_test {

enum class Category { kHardware, kDriver, kService };
enum class Severity { kCritical, kWarning };

struct CheckResult {
  bool passed = false;
  std::string detail;

  static CheckResult ok(std::string detail = "") {
    return {true, std::move(detail)};
  }
  static CheckResult fail(std::string detail) {
    return {false, std::move(detail)};
  }
};

using CheckFn = std::function<CheckResult()>;

struct CheckItem {
  std::string name;
  Category category;
  Severity severity;
  CheckFn fn;
};

struct ItemReport {
  std::string name;
  Category category;
  Severity severity;
  CheckResult result;
};

struct SelfTestReport {
  std::vector<ItemReport> items;

  bool all_passed() const;
  /// 任一 critical 项失败 → 应拒绝创建会话 (IF-01)。
  bool has_critical_failure() const;
  size_t passed_count() const;
  size_t failed_count() const;
};

/// 自检序列; 按 硬件→驱动→服务 三阶段顺序执行所有项。
class SelfTest {
 public:
  void add(CheckItem item);
  SelfTestReport run() const;
  size_t size() const { return items_.size(); }
  const std::vector<CheckItem>& items() const { return items_; }

 private:
  std::vector<CheckItem> items_;
};

// ---- 内置检查 ----
CheckFn check_path_exists(std::string path);
CheckFn check_min_free_gb(std::string path, double min_gb);
CheckFn check_writable(std::string path);
/// 写 1 MB 文件测 IO 速度（至少 N MB/s）。返回 CheckResult 包含速度。
CheckFn check_io_speed(std::string path, double min_mbps);
/// 检查 ROS 2 时钟源是否正常：time_sync_node 是否已发布 /clock/sync
/// （通过读取本进程是否已收到任何 ROS 时间事件来判断）。
CheckFn check_ros_clock_alive();

const char* to_string(Category c);

}  // namespace self_test

#endif  // SELF_TEST__SELF_TEST_HPP_
