// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// edge_agent_core 基础类型 (S02.2)。
// 全框架统一数据契约的 C++ 侧表示; 与 edge_agent_msgs / S02.1 协议文档一致。
#ifndef EDGE_AGENT_CORE__TYPES_HPP_
#define EDGE_AGENT_CORE__TYPES_HPP_

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace edge_agent_core {

/// GRTC 纳秒时间戳 (nRF54L15 52位硬件时钟; 全系统唯一时间基准)。
using GrtcTimestamp = uint64_t;

/// 会话元数据 (IF-24 创建会话入参)。
struct SessionMeta {
  std::string operator_id;             ///< 操作员 ID (IF-03 登录绑定)
  std::string scene;                   ///< 场景标签
  std::vector<std::string> devices;    ///< 参与设备 SN 列表
  GrtcTimestamp start_ts_ns = 0;       ///< 起始 GRTC 时间戳
};

/// 一次采集会话 (本地 UUID4, 离线创建 IF-09)。
struct Session {
  std::string session_id;              ///< 本地 UUID4
  std::string storage_path;            ///< 本地 MCAP 目录 / 云端路径
  std::string operator_name;           ///< 操作员姓名（IF-03）
  std::map<std::string, std::string> metadata;  ///< 自定义键值对（task_type / workstation 等）
  SessionMeta meta;

  bool valid() const { return !session_id.empty(); }
};

/// 帧级校验结论 (DevicePlugin::validate_frame)。
enum class ValidationStatus { kAccept, kReject, kDegrade };

struct ValidationResult {
  ValidationStatus status = ValidationStatus::kAccept;
  std::string reason;

  static ValidationResult accept() { return {ValidationStatus::kAccept, {}}; }
  static ValidationResult reject(std::string r) {
    return {ValidationStatus::kReject, std::move(r)};
  }
  static ValidationResult degrade(std::string r) {
    return {ValidationStatus::kDegrade, std::move(r)};
  }

  /// 是否允许写入 (拒绝以外都写)。
  bool accepted() const { return status != ValidationStatus::kReject; }
};

/// 关闭会话后的汇总 (IF-27 之前的本地统计)。
struct SessionSummary {
  std::string session_id;
  std::vector<std::string> files;      ///< 本会话产生的 MCAP 文件
  uint64_t frames_total = 0;
  uint64_t frames_dropped = 0;         ///< 被 validate 拒绝的帧
  uint64_t bytes_written = 0;
  double quality_score = -1.0;         ///< 本地未知 = -1, 云端回填
};

}  // namespace edge_agent_core

#endif  // EDGE_AGENT_CORE__TYPES_HPP_
