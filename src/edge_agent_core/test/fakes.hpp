// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 测试替身: FakePlugin + InMemoryTransport。
#ifndef EDGE_AGENT_CORE__TEST__FAKES_HPP_
#define EDGE_AGENT_CORE__TEST__FAKES_HPP_

#include <cstring>
#include <string>
#include <vector>

#include "edge_agent_core/device_plugin.hpp"
#include "edge_agent_core/transport.hpp"

namespace edge_agent_core {

/// payload 布局: [8B ts | 4B seq] 小端; 便于断言。
inline std::vector<std::byte> make_payload(uint64_t ts, uint32_t seq,
                                           size_t pad = 0) {
  std::vector<std::byte> raw(12 + pad);
  for (int i = 0; i < 8; ++i)
    raw[i] = static_cast<std::byte>((ts >> (8 * i)) & 0xFF);
  for (int i = 0; i < 4; ++i)
    raw[8 + i] = static_cast<std::byte>((seq >> (8 * i)) & 0xFF);
  return raw;
}

class FakePlugin : public DevicePlugin {
 public:
  std::string get_device_type() const override { return "fake_device"; }

  std::vector<TopicSchema> get_schemas() const override {
    return {{"/fake/data", {"fake/Data", "ros2msg", "uint64 ts\nuint32 seq\n"}}};
  }

  McapFrame adapt_frame(const std::vector<std::byte>& raw,
                        const std::string& topic) override {
    McapFrame f;
    f.topic = topic;
    f.payload = raw;
    if (raw.size() >= 12) {
      uint64_t ts = 0;
      for (int i = 0; i < 8; ++i)
        ts |= static_cast<uint64_t>(std::to_integer<uint8_t>(raw[i])) << (8 * i);
      uint32_t seq = 0;
      for (int i = 0; i < 4; ++i)
        seq |= static_cast<uint32_t>(std::to_integer<uint8_t>(raw[8 + i]))
               << (8 * i);
      f.grtc_ts_ns = ts;
      f.seq = seq;
    }
    return f;
  }

  ValidationResult validate_frame(const McapFrame& frame) override {
    if (frame.payload.empty()) return ValidationResult::reject("empty payload");
    return ValidationResult::accept();
  }
};

class InMemoryTransport : public Transport {
 public:
  RegisterResult register_device(const RegisterRequest& req) override {
    last_sn = req.sn;
    return {true, "CERT-" + req.sn, ""};
  }
  std::string create_session(const Session& s) override { return s.session_id; }
  ChunkResult upload_chunk(const std::string&, uint32_t idx, uint32_t,
                           const std::string&,
                           const std::vector<std::byte>&) override {
    received.push_back(idx);
    return {true, idx, ""};
  }
  std::vector<uint32_t> get_received_chunks(const std::string&) override {
    return received;
  }
  SessionSummary complete(const std::string& sid,
                          const std::string&) override {
    SessionSummary s;
    s.session_id = sid;
    return s;
  }

  // ── X.509 认证 stub ─────────────────────
  DeviceRegisterResult device_register(const DeviceCredentials& cred) override {
    last_sn = cred.device_sn;
    DeviceRegisterResult r;
    r.ok = true;
    r.device_id = cred.device_sn;
    r.device_cert_pem = "CERT-" + cred.device_sn;
    return r;
  }
  CertRotateResult rotate_device_cert() override { return {true, "ROTATED", "", ""}; }
  OperatorJwtResult refresh_operator_jwt() override { return {true, "AT", "RT", 7200, ""}; }
  void set_cert_paths(const std::string&, const std::string&) override {}
  void set_jwt_cache_path(const std::string&) override {}
  bool heartbeat(const HeartbeatPayload&) override { return true; }
  bool update_session(const std::string&, const SessionUpdate&) override { return true; }
  bool post_alert(const AlertPayload&) override { return true; }

  std::string last_sn;
  std::vector<uint32_t> received;
};

}  // namespace edge_agent_core

#endif  // EDGE_AGENT_CORE__TEST__FAKES_HPP_
