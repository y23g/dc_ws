// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "cloud_bridge_ros/operator_sync_node.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <fstream>
#include <regex>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crypto/sha256.hpp"

namespace cloud_bridge_ros {
namespace {

struct OperatorBinding {
  std::string fp_template_id;
  std::string operator_id;
  std::string name;
  std::string role;
};

std::string JsonEscape(const std::string& value) {
  std::ostringstream out;
  for (const char c : value) {
    switch (c) {
      case '\\': out << "\\\\"; break;
      case '"': out << "\\\""; break;
      case '\n': out << "\\n"; break;
      case '\r': out << "\\r"; break;
      case '\t': out << "\\t"; break;
      default:
        if (static_cast<unsigned char>(c) < 0x20) {
          char buf[8];
          std::snprintf(buf, sizeof(buf), "\\u%04x", c);
          out << buf;
        } else {
          out << c;
        }
    }
  }
  return out.str();
}

std::string JsonString(const std::string& value) {
  return "\"" + JsonEscape(value) + "\"";
}

std::string ReadFile(const std::string& path) {
  std::ifstream in(path);
  if (!in) return "";
  std::ostringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

std::string ExtractStringField(const std::string& json,
                               const std::string& key) {
  const std::regex re("\"" + key + "\"\\s*:\\s*\"((?:\\\\.|[^\"])*)\"");
  std::smatch m;
  if (!std::regex_search(json, m, re)) return "";
  return m[1].str();
}

std::vector<OperatorBinding> ParseOperatorMap(const std::string& json) {
  std::vector<OperatorBinding> result;
  const std::regex entry_re("\"([^\"]+)\"\\s*:\\s*\\{([^}]*)\\}");
  auto begin = std::sregex_iterator(json.begin(), json.end(), entry_re);
  auto end = std::sregex_iterator();
  for (auto it = begin; it != end; ++it) {
    OperatorBinding op;
    op.fp_template_id = (*it)[1].str();
    const std::string body = (*it)[2].str();
    op.operator_id = ExtractStringField(body, "operator_id");
    op.name = ExtractStringField(body, "name");
    op.role = ExtractStringField(body, "role");
    if (!op.operator_id.empty()) {
      result.push_back(op);
    }
  }
  std::sort(result.begin(), result.end(),
            [](const OperatorBinding& a, const OperatorBinding& b) {
              if (a.operator_id != b.operator_id) {
                return a.operator_id < b.operator_id;
              }
              return a.fp_template_id < b.fp_template_id;
            });
  return result;
}

std::string OperatorsJson(const std::vector<OperatorBinding>& operators) {
  std::ostringstream out;
  out << "[";
  for (size_t i = 0; i < operators.size(); ++i) {
    if (i != 0) out << ",";
    const auto& op = operators[i];
    out << "{"
        << "\"operator_id\":" << JsonString(op.operator_id) << ","
        << "\"name\":" << JsonString(op.name) << ","
        << "\"role\":" << JsonString(op.role) << ","
        << "\"fp_template_id\":" << JsonString(op.fp_template_id) << ","
        << "\"deleted\":false"
        << "}";
  }
  out << "]";
  return out.str();
}

std::string Sha256Hex(const std::string& value) {
  return crypto::sha256_hex(reinterpret_cast<const uint8_t*>(value.data()),
                            value.size());
}

}  // namespace

OperatorSyncNode::OperatorSyncNode(
    std::shared_ptr<edge_agent_transport_http::HttpMtlsTransport> transport,
    const rclcpp::NodeOptions& options)
    : Node("operator_sync_node", options) {
  config_ = LoadCloudBridgeConfig(this);
  operator_map_path_ = declare_parameter<std::string>(
      "operator_map_path", "/home/rpdzkj/fingerprint_operators.json");
  transport_ = transport ? std::move(transport) : CreateHttpTransport(config_);

  startup_timer_ = create_wall_timer(std::chrono::seconds(5), [this] {
    startup_timer_->cancel();
    SyncOnce();
  });
  sync_timer_ = create_wall_timer(std::chrono::minutes(10), [this] {
    SyncOnce();
  });

  RCLCPP_INFO(get_logger(), "operator_sync_node ready: map=%s",
              operator_map_path_.c_str());
}

void OperatorSyncNode::SyncOnce() {
  const std::string content = ReadFile(operator_map_path_);
  if (content.empty()) {
    RCLCPP_WARN(get_logger(), "operator map empty or unreadable: %s",
                operator_map_path_.c_str());
    return;
  }
  const auto operators = ParseOperatorMap(content);
  if (operators.empty()) {
    RCLCPP_WARN(get_logger(), "operator map has no valid operators: %s",
                operator_map_path_.c_str());
    return;
  }
  const std::string operators_json = OperatorsJson(operators);
  const std::string local_hash = Sha256Hex(operators_json);
  std::ostringstream body;
  body << "{"
       << "\"device_sn\":" << JsonString(config_.device_sn) << ","
       << "\"local_hash\":" << JsonString(local_hash) << ","
       << "\"operators\":" << operators_json
       << "}";

  std::string response;
  const bool ok = transport_->sync_operators(body.str(), &response);
  if (ok) {
    RCLCPP_INFO(get_logger(), "operator sync OK count=%zu hash=%s",
                operators.size(), local_hash.c_str());
  } else {
    RCLCPP_WARN(get_logger(), "operator sync FAIL count=%zu response=%s",
                operators.size(), response.c_str());
  }
}

}  // namespace cloud_bridge_ros
