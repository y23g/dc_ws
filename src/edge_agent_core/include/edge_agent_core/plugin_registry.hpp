// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 插件注册表 (S02.2, 架构 2.2.1)。
#ifndef EDGE_AGENT_CORE__PLUGIN_REGISTRY_HPP_
#define EDGE_AGENT_CORE__PLUGIN_REGISTRY_HPP_

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "edge_agent_core/device_plugin.hpp"

namespace edge_agent_core {

class PluginRegistry {
 public:
  /// 注册插件; 同名覆盖。device_type 取自 plugin->get_device_type()。
  void register_plugin(std::shared_ptr<DevicePlugin> plugin);

  /// 取插件; 不存在返回 nullptr。
  std::shared_ptr<DevicePlugin> get(const std::string& device_type) const;

  bool contains(const std::string& device_type) const;

  std::vector<std::string> device_types() const;

  size_t size() const { return plugins_.size(); }

 private:
  std::unordered_map<std::string, std::shared_ptr<DevicePlugin>> plugins_;
};

}  // namespace edge_agent_core

#endif  // EDGE_AGENT_CORE__PLUGIN_REGISTRY_HPP_
