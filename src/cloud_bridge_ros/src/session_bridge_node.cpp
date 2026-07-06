// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 会话桥接节点：订阅 /session_state，把会话元数据 + MCAP 文件上云
#include "cloud_bridge_ros/session_bridge_node.hpp"

#include <filesystem>
#include <memory>
#include <string>

#include "rclcpp/rclcpp.hpp"
#include "edge_agent_core/types.hpp"
#include "edge_agent_transport_http/http_mtls_transport.hpp"

namespace cloud_bridge_ros {

namespace fs = std::filesystem;

using edge_agent_msgs::msg::SessionState;
using edge_agent_core::Session;
using edge_agent_core::SessionMeta;
using edge_agent_core::SessionUpdate;

namespace {
constexpr const char* kMcapDir = "/var/lib/zing1/recordings";
constexpr const char* kDeviceSn = "spacebox_001";  // TODO: 从 device_id 拿
}  // namespace

namespace {
void try_declare(rclcpp::Node* n, const std::string& name, const std::string& def) {
  try { n->declare_parameter(name, def); }
  catch (const rclcpp::exceptions::ParameterAlreadyDeclaredException&) {}
}
}  // namespace

SessionBridgeNode::SessionBridgeNode(
    std::shared_ptr<edge_agent_core::Transport> transport,
    const rclcpp::NodeOptions& options)
    : Node("session_bridge_node", options) {
  if (transport) {
    transport_ = std::move(transport);
    RCLCPP_INFO(get_logger(), "使用外部 transport 注入");
  } else {
    try_declare(this, "jeecgboot_url", "https://192.168.1.50:8443");
    try_declare(this, "cert_path", "/var/lib/zing1/certs/device.crt");
    try_declare(this, "key_path", "/var/lib/zing1/certs/device.key");
    try_declare(this, "jwt_cache_path", "/var/lib/zing1/jwt_cache.json");
    std::string base_url = get_parameter("jeecgboot_url").as_string();
    auto http = std::make_shared<edge_agent_transport_http::HttpMtlsTransport>(base_url);
    http->set_cert_paths(
        get_parameter("cert_path").as_string(),
        get_parameter("key_path").as_string());
    http->set_jwt_cache_path(
        get_parameter("jwt_cache_path").as_string());
    transport_ = http;
  }
  uploader_ = std::make_shared<uploader::SessionUploader>(transport_, 3);

  sub_ = create_subscription<SessionState>(
      "/session_state", 10,
      [this](const SessionState::SharedPtr msg) { on_state(msg); });

  RCLCPP_INFO(get_logger(), "session_bridge_node 启动");
}

void SessionBridgeNode::on_state(const SessionState::SharedPtr msg) {
  if (!transport_) return;

  const uint8_t st = msg->state;

  // STATE_READY → 建云端会话
  if (st == SessionState::STATE_READY && current_cloud_session_id_.empty()) {
    Session s;
    s.session_id = msg->session_id;
    s.operator_name = msg->operator_id;  // 暂用 operator_id 兜底
    s.meta.operator_id = msg->operator_id;
    s.meta.scene = msg->scene;
    s.meta.start_ts_ns = msg->start_ts_ns;
    s.meta.devices.push_back(kDeviceSn);

    current_cloud_session_id_ = transport_->create_session(s);
    if (current_cloud_session_id_.empty()) {
      RCLCPP_ERROR(get_logger(), "create_session 失败：session_id=%s",
                   msg->session_id.c_str());
    } else {
      RCLCPP_INFO(get_logger(), "create_session 成功：local=%s → cloud=%s",
                  msg->session_id.c_str(),
                  current_cloud_session_id_.c_str());
    }
    return;
  }

  // STATE_STOPPING → 触发上传 + 标完成
  if (st == SessionState::STATE_STOPPING &&
      !current_cloud_session_id_.empty()) {
    fs::path mcap_path = fs::path(kMcapDir) /
                         (msg->session_id + ".mcap");
    if (!fs::exists(mcap_path)) {
      RCLCPP_ERROR(get_logger(), "MCAP 文件不存在：%s", mcap_path.c_str());
    } else if (uploader_) {
      Session s;
      s.session_id = msg->session_id;
      s.operator_name = msg->operator_id;
      s.meta.operator_id = msg->operator_id;
      s.meta.scene = msg->scene;
      s.meta.start_ts_ns = msg->start_ts_ns;

      auto stats = uploader_->upload(s, mcap_path.string());
      if (stats.ok) {
        RCLCPP_INFO(get_logger(),
                    "upload OK: %u/%u chunks, sha=%s",
                    stats.uploaded, stats.total_chunks,
                    stats.file_sha256.c_str());
      } else {
        RCLCPP_ERROR(get_logger(), "upload FAIL: %s", stats.error.c_str());
      }
    }

    // 标完成
    SessionUpdate u;
    u.status = "completed";
    u.end_ts_ns = msg->start_ts_ns;  // TODO: 用实际结束时间
    u.duration_s = 0;                 // TODO: 从 session_manager 拿
    u.notes = "";
    transport_->update_session(current_cloud_session_id_, u);

    current_cloud_session_id_.clear();
  }
}

}  // namespace cloud_bridge_ros
