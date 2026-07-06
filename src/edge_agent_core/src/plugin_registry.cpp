// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "edge_agent_core/plugin_registry.hpp"

#include <utility>

namespace edge_agent_core {

void PluginRegistry::register_plugin(std::shared_ptr<DevicePlugin> plugin) {
  if (!plugin) return;
  plugins_[plugin->get_device_type()] = std::move(plugin);
}

std::shared_ptr<DevicePlugin> PluginRegistry::get(
    const std::string& device_type) const {
  auto it = plugins_.find(device_type);
  return it == plugins_.end() ? nullptr : it->second;
}

bool PluginRegistry::contains(const std::string& device_type) const {
  return plugins_.find(device_type) != plugins_.end();
}

std::vector<std::string> PluginRegistry::device_types() const {
  std::vector<std::string> out;
  out.reserve(plugins_.size());
  for (const auto& kv : plugins_) out.push_back(kv.first);
  return out;
}

}  // namespace edge_agent_core
