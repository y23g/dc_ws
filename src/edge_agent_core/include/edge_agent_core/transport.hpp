// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// Transport 抽象 (S02.2, 架构 2.2.2)。
// 屏蔽 gRPC / HTTP / MQTT 差异; 具体实现见 edge_agent_transport (S09)。
// core 仅定义接口 + 提供 InMemoryTransport 测试替身。
#ifndef EDGE_AGENT_CORE__TRANSPORT_HPP_
#define EDGE_AGENT_CORE__TRANSPORT_HPP_

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "edge_agent_core/types.hpp"

namespace edge_agent_core {

/// 设备注册请求 (IF-23)。
struct RegisterRequest {
  std::string sn;
  std::string device_type;
  std::string fw_ver;
  std::string public_key;  ///< RSA 公钥 PEM
};

struct RegisterResult {
  bool ok = false;
  std::string device_cert;  ///< X.509 证书
  std::string error;
};

/// 单分片上传结果 (IF-25)。
struct ChunkResult {
  bool ok = false;
  uint32_t chunk_index = 0;
  std::string error;
};

// ── X.509 认证结构体（必须在 Transport 类之前定义）──────────
// ── 设备凭据（用于首次注册）──────────────
struct DeviceCredentials {
  std::string device_sn;
  std::string device_secret;        // 出厂预置密钥
  std::string public_key_pem;       // RSA-2048 公钥 PEM
};

// ── 注册结果（含 X.509 证书）────────────
struct DeviceRegisterResult {
  bool ok = false;
  std::string device_id;
  std::string device_cert_pem;     // X.509 PEM
  std::string access_token;        // operator JWT, 2h
  std::string refresh_token;       // 30 天
  int expires_in_s = 0;
  std::string error;
};

// ── 操作员 JWT 刷新结果 ─────────────────
struct OperatorJwtResult {
  bool ok = false;
  std::string access_token;
  std::string refresh_token;
  int expires_in_s = 0;
  std::string error;
};

// ── 证书续期结果 ─────────────────────
struct CertRotateResult {
  bool ok = false;
  std::string new_cert_pem;
  std::string not_after;           // ISO 8601 过期时间
  std::string error;
};

// ── 心跳负载 ─────────────────────────
struct HeartbeatPayload {
  uint8_t battery_pct = 0;
  double storage_free_gb = 0.0;
  double cpu_pct = 0.0;
  double mem_pct = 0.0;
  std::map<std::string, std::string> sensor_status;  // device_sn → ONLINE/OFFLINE
  uint64_t ts_ns = 0;
};

// ── 告警负载 ─────────────────────────
struct AlertPayload {
  std::string alert_type;          // USB_DISCONNECT / SENSOR_FAIL / ...
  std::string severity;            // INFO / WARNING / ERROR
  std::string message;
  uint64_t ts_ns = 0;
  std::map<std::string, std::string> context;
};

// ── 会话元数据更新 ────────────────────
struct SessionUpdate {
  std::string status;              // COMPLETED / ABORTED / ...
  uint64_t end_ts_ns = 0;
  uint32_t duration_s = 0;
  std::vector<std::string> tags;
  std::string notes;
};

class Transport {
 public:
  virtual ~Transport() = default;

  /// IF-23 设备注册, 换取证书。
  virtual RegisterResult register_device(const RegisterRequest& req) = 0;

  /// IF-24 创建云端会话, 返回云端确认的 session_id (失败返回空串)。
  virtual std::string create_session(const Session& session) = 0;

  /// IF-25 上传一个分片。
  virtual ChunkResult upload_chunk(const std::string& session_id,
                                   uint32_t chunk_index, uint32_t total_chunks,
                                   const std::string& chunk_sha256,
                                   const std::vector<std::byte>& data) = 0;

  /// IF-26 查询已收分片 (断点续传)。
  virtual std::vector<uint32_t> get_received_chunks(
      const std::string& session_id) = 0;

  /// IF-27 上传完成, 整文件 SHA256 校验, 触发流水线。
  virtual SessionSummary complete(const std::string& session_id,
                                  const std::string& file_sha256) = 0;

  // ── X.509 认证 ─────────────────────
  // 首次注册：用 device_secret 鉴权，返回设备证书 + 初始 JWT
  virtual DeviceRegisterResult device_register(
      const DeviceCredentials&) = 0;

  // 用旧私钥生成 CSR，mTLS 调此接口续期证书
  virtual CertRotateResult rotate_device_cert() = 0;

  // ── 操作员 JWT ─────────────────────
  // access_token 过期前刷新
  virtual OperatorJwtResult refresh_operator_jwt() = 0;

  // ── 配置路径 ─────────────────────
  virtual void set_cert_paths(const std::string& cert_path,
                            const std::string& key_path) = 0;
  virtual void set_jwt_cache_path(const std::string& path) = 0;

  // ── 设备操作 ─────────────────────
  virtual bool heartbeat(const HeartbeatPayload&) = 0;

  // ── 会话操作 ─────────────────────
  virtual bool update_session(const std::string& cloud_session_id,
                            const SessionUpdate&) = 0;

  // ── 告警 ─────────────────────
  virtual bool post_alert(const AlertPayload&) = 0;
};

}  // namespace edge_agent_core

#endif  // EDGE_AGENT_CORE__TRANSPORT_HPP_
