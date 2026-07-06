// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// DevicePlugin 插件接口 (S02.2, 架构 2.2.1)。
// 所有设备(自研/第三方)通过实现本接口接入; 新增设备无需改核心管道。
#ifndef EDGE_AGENT_CORE__DEVICE_PLUGIN_HPP_
#define EDGE_AGENT_CORE__DEVICE_PLUGIN_HPP_

#include <cstddef>
#include <string>
#include <vector>

#include "edge_agent_core/mcap_frame.hpp"

namespace edge_agent_core {

class DevicePlugin {
 public:
  virtual ~DevicePlugin() = default;

  /// 设备类型标识, 如 "zing1_kit_space" / "force_sensor"。
  virtual std::string get_device_type() const = 0;

  /// 该设备所有 Topic 的 Schema 绑定 (topic → schema)。
  virtual std::vector<TopicSchema> get_schemas() const = 0;

  /// 原始数据帧 → 标准 McapFrame (含 GRTC 时间戳)。
  virtual McapFrame adapt_frame(const std::vector<std::byte>& raw,
                                const std::string& topic) = 0;

  /// 帧级校验: 通过 / 拒绝 / 降级。
  virtual ValidationResult validate_frame(const McapFrame& frame) = 0;
};

}  // namespace edge_agent_core

#endif  // EDGE_AGENT_CORE__DEVICE_PLUGIN_HPP_
