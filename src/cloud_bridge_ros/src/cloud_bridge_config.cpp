// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "cloud_bridge_ros/cloud_bridge_config.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>

namespace cloud_bridge_ros {
namespace {
namespace fs = std::filesystem;

std::string Trim(std::string value) {
  auto not_space = [](unsigned char c) { return !std::isspace(c); };
  value.erase(value.begin(),
              std::find_if(value.begin(), value.end(), not_space));
  value.erase(std::find_if(value.rbegin(), value.rend(), not_space).base(),
              value.end());
  if (value.size() >= 2 &&
      ((value.front() == '"' && value.back() == '"') ||
       (value.front() == '\'' && value.back() == '\''))) {
    value = value.substr(1, value.size() - 2);
  }
  return value;
}

std::unordered_map<std::string, std::string> ReadYamlLike(
    const std::string& path) {
  std::unordered_map<std::string, std::string> result;
  std::ifstream in(path);
  if (!in) return result;
  std::string line;
  while (std::getline(in, line)) {
    const auto comment = line.find('#');
    if (comment != std::string::npos) line = line.substr(0, comment);
    const auto colon = line.find(':');
    if (colon == std::string::npos) continue;
    const std::string key = Trim(line.substr(0, colon));
    const std::string value = Trim(line.substr(colon + 1));
    if (!key.empty()) result[key] = value;
  }
  return result;
}

template <typename T>
T DeclareOrGet(rclcpp::Node* node, const std::string& name, const T& def) {
  try {
    return node->declare_parameter<T>(name, def);
  } catch (const rclcpp::exceptions::ParameterAlreadyDeclaredException&) {
    return node->get_parameter(name).get_value<T>();
  }
}

void ApplyString(const std::unordered_map<std::string, std::string>& yaml,
                 const std::string& key, std::string* target) {
  auto it = yaml.find(key);
  if (it != yaml.end() && !it->second.empty()) *target = it->second;
}

void ApplyInt(const std::unordered_map<std::string, std::string>& yaml,
              const std::string& key, int* target) {
  auto it = yaml.find(key);
  if (it == yaml.end() || it->second.empty()) return;
  try {
    *target = std::stoi(it->second);
  } catch (...) {
  }
}

void ApplySize(const std::unordered_map<std::string, std::string>& yaml,
               const std::string& key, size_t* target) {
  auto it = yaml.find(key);
  if (it == yaml.end() || it->second.empty()) return;
  try {
    *target = static_cast<size_t>(std::stoull(it->second));
  } catch (...) {
  }
}

}  // namespace

CloudBridgeConfig LoadCloudBridgeConfig(rclcpp::Node* node) {
  CloudBridgeConfig config;
  config.config_path =
      DeclareOrGet<std::string>(node, "config_path", config.config_path);
  const auto yaml = ReadYamlLike(config.config_path);

  ApplyString(yaml, "base_url", &config.base_url);
  ApplyString(yaml, "device_sn", &config.device_sn);
  ApplyString(yaml, "device_type", &config.device_type);
  ApplyString(yaml, "fw_ver", &config.fw_ver);
  ApplyString(yaml, "operator_id", &config.operator_id);
  ApplyString(yaml, "device_secret", &config.device_secret);
  ApplyString(yaml, "scene_label", &config.scene_label);
  ApplyString(yaml, "mcap_root", &config.mcap_root);
  ApplyString(yaml, "ca_cert", &config.ca_cert);
  ApplyString(yaml, "cert_path", &config.cert_path);
  ApplyString(yaml, "key_path", &config.key_path);
  ApplyString(yaml, "jwt_cache", &config.jwt_cache);
  ApplyString(yaml, "pending_db", &config.pending_db);
  ApplySize(yaml, "chunk_size_bytes", &config.chunk_size_bytes);
  ApplyInt(yaml, "heartbeat_interval_seconds",
           &config.heartbeat_interval_seconds);

  config.base_url =
      DeclareOrGet<std::string>(node, "base_url", config.base_url);
  config.device_sn =
      DeclareOrGet<std::string>(node, "device_sn", config.device_sn);
  config.device_type =
      DeclareOrGet<std::string>(node, "device_type", config.device_type);
  config.fw_ver = DeclareOrGet<std::string>(node, "fw_ver", config.fw_ver);
  config.operator_id =
      DeclareOrGet<std::string>(node, "operator_id", config.operator_id);
  config.device_secret =
      DeclareOrGet<std::string>(node, "device_secret", config.device_secret);
  config.scene_label =
      DeclareOrGet<std::string>(node, "scene_label", config.scene_label);
  config.mcap_root =
      DeclareOrGet<std::string>(node, "mcap_root", config.mcap_root);
  config.ca_cert =
      DeclareOrGet<std::string>(node, "ca_cert", config.ca_cert);
  config.cert_path =
      DeclareOrGet<std::string>(node, "cert_path", config.cert_path);
  config.key_path =
      DeclareOrGet<std::string>(node, "key_path", config.key_path);
  config.jwt_cache =
      DeclareOrGet<std::string>(node, "jwt_cache", config.jwt_cache);
  config.pending_db =
      DeclareOrGet<std::string>(node, "pending_db", config.pending_db);
  config.chunk_size_bytes = static_cast<size_t>(DeclareOrGet<int>(
      node, "chunk_size_bytes", static_cast<int>(config.chunk_size_bytes)));
  config.heartbeat_interval_seconds = DeclareOrGet<int>(
      node, "heartbeat_interval_seconds",
      config.heartbeat_interval_seconds);
  return config;
}

std::shared_ptr<edge_agent_transport_http::HttpMtlsTransport>
CreateHttpTransport(const CloudBridgeConfig& config) {
  auto transport =
      std::make_shared<edge_agent_transport_http::HttpMtlsTransport>(
          config.base_url);
  transport->set_ca_cert_path(config.ca_cert);
  transport->set_cert_paths(config.cert_path, config.key_path);
  transport->set_jwt_cache_path(config.jwt_cache);
  transport->set_device_identity(config.device_sn, config.device_type,
                                 config.fw_ver, config.operator_id);
  transport->set_device_secret(config.device_secret);
  if (!fs::exists(config.cert_path) || !fs::exists(config.jwt_cache)) {
    edge_agent_core::DeviceCredentials credentials;
    credentials.device_sn = config.device_sn;
    credentials.device_secret = config.device_secret;
    const auto result = transport->device_register(credentials);
    (void)result;
  }
  return transport;
}

}  // namespace cloud_bridge_ros
