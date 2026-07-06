// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 假手套插件: 生成力觉矩阵(ForceMatrix) 和 弯曲传感(FlexData) 模拟数据。
// 用于验证 DevicePlugin → DeviceAgent → MCAP 全链路，不依赖真硬件。

#ifndef FAKE_DEVICE_PLUGIN__FAKE_GLOVE_PLUGIN_HPP_
#define FAKE_DEVICE_PLUGIN__FAKE_GLOVE_PLUGIN_HPP_

#include <cstdint>
#include <string>
#include <vector>

#include "edge_agent_core/device_plugin.hpp"
#include "edge_agent_core/mcap_frame.hpp"

namespace fake_device_plugin {

/// 模拟手套设备: 发布 ForceMatrix (100Hz) 和 FlexData (200Hz)。
class FakeGlovePlugin : public edge_agent_core::DevicePlugin {
 public:
  explicit FakeGlovePlugin(uint64_t start_ts_ns = 0);

  std::string get_device_type() const override;
  std::vector<edge_agent_core::TopicSchema> get_schemas() const override;

  edge_agent_core::McapFrame adapt_frame(
      const std::vector<std::byte>& raw,
      const std::string& topic) override;

  edge_agent_core::ValidationResult validate_frame(
      const edge_agent_core::McapFrame& frame) override;

  // 供外部调用的数据生成方法: 直接生成已经封装好的 McapFrame。
  edge_agent_core::McapFrame make_force_frame();
  edge_agent_core::McapFrame make_flex_frame();

 private:
  uint64_t base_ts_ns_;
  uint32_t force_seq_ = 0;
  uint32_t flex_seq_ = 0;
};

}  // namespace fake_device_plugin

#endif  // FAKE_DEVICE_PLUGIN__FAKE_GLOVE_PLUGIN_HPP_
