// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 测试用上传 Transport: 可预置已收分片、模拟瞬时/永久失败。
#ifndef UPLOADER__TEST__FAKE_UPLOAD_TRANSPORT_HPP_
#define UPLOADER__TEST__FAKE_UPLOAD_TRANSPORT_HPP_

#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "edge_agent_core/transport.hpp"

namespace uploader {

class FakeUploadTransport : public edge_agent_core::Transport {
 public:
  edge_agent_core::RegisterResult register_device(
      const edge_agent_core::RegisterRequest&) override {
    return {true, "CERT", ""};
  }

  std::string create_session(const edge_agent_core::Session& s) override {
    return create_ok ? s.session_id : "";
  }

  std::vector<uint32_t> get_received_chunks(const std::string&) override {
    return {preset_received.begin(), preset_received.end()};
  }

  edge_agent_core::ChunkResult upload_chunk(
      const std::string&, uint32_t idx, uint32_t, const std::string& sha,
      const std::vector<std::byte>&) override {
    // 模拟前 fail_first_attempts 次全局失败 (瞬时故障)。
    if (failures_so_far < fail_first_attempts) {
      ++failures_so_far;
      return {false, idx, "transient"};
    }
    if (always_fail) return {false, idx, "permanent"};
    uploaded[idx] = sha;
    return {true, idx, ""};
  }

  edge_agent_core::SessionSummary complete(const std::string& sid,
                                           const std::string& sha) override {
    completed_sha = sha;
    edge_agent_core::SessionSummary s;
    s.session_id = complete_ok ? sid : "";
    return s;
  }

  // 可配置行为
  std::set<uint32_t> preset_received;
  int fail_first_attempts = 0;
  bool always_fail = false;
  bool create_ok = true;
  bool complete_ok = true;

  // 观测
  std::unordered_map<uint32_t, std::string> uploaded;  // idx → sha
  std::string completed_sha;
  int failures_so_far = 0;

  // X.509
  edge_agent_core::DeviceRegisterResult device_register(
      const edge_agent_core::DeviceCredentials&) override {
    return {true, "fake_device_id", "CERT", "fake_access", "fake_refresh", 7200, ""};
  }
  edge_agent_core::CertRotateResult rotate_device_cert() override {
    return {true, "NEW_CERT", "2028-06-28T00:00:00Z", ""};
  }

  // JWT
  edge_agent_core::OperatorJwtResult refresh_operator_jwt() override {
    return {true, "new_access", "new_refresh", 7200, ""};
  }

  // 配置
  void set_cert_paths(const std::string&, const std::string&) override {}
  void set_jwt_cache_path(const std::string&) override {}

  // 操作
  bool heartbeat(const edge_agent_core::HeartbeatPayload&) override { return true; }
  bool update_session(const std::string&,
                      const edge_agent_core::SessionUpdate&) override { return true; }
  bool post_alert(const edge_agent_core::AlertPayload&) override { return true; }
};

}  // namespace uploader

#endif  // UPLOADER__TEST__FAKE_UPLOAD_TRANSPORT_HPP_
