#ifndef EDGE_AGENT_TRANSPORT_HTTP__HTTP_MTLS_TRANSPORT_HPP_
#define EDGE_AGENT_TRANSPORT_HTTP__HTTP_MTLS_TRANSPORT_HPP_
#include <memory>
#include <string>
#include "edge_agent_core/transport.hpp"
namespace edge_agent_transport_http {
class HttpMtlsTransport : public edge_agent_core::Transport {
 public:
  explicit HttpMtlsTransport(const std::string& base_url);
  ~HttpMtlsTransport() override;
  // 兼容旧 IF-23 (无 mTLS, 仅测试)
  edge_agent_core::RegisterResult register_device(const edge_agent_core::RegisterRequest&) override;
  edge_agent_core::DeviceRegisterResult device_register(const edge_agent_core::DeviceCredentials&) override;
  edge_agent_core::CertRotateResult rotate_device_cert() override;
  edge_agent_core::OperatorJwtResult refresh_operator_jwt() override;
  void set_cert_paths(const std::string&, const std::string&) override;
  void set_jwt_cache_path(const std::string&) override;
  bool heartbeat(const edge_agent_core::HeartbeatPayload&) override;
  std::string create_session(const edge_agent_core::Session&) override;
  bool update_session(const std::string&, const edge_agent_core::SessionUpdate&) override;
  edge_agent_core::ChunkResult upload_chunk(const std::string&, uint32_t, uint32_t, const std::string&, const std::vector<std::byte>&) override;
  std::vector<uint32_t> get_received_chunks(const std::string&) override;
  edge_agent_core::SessionSummary complete(const std::string&, const std::string&) override;
  bool post_alert(const edge_agent_core::AlertPayload&) override;
 private:
  class Impl;
  std::unique_ptr<Impl> pimpl_;
};
}  // namespace edge_agent_transport_http
#endif  // HTTP_MTLS_TRANSPORT_HPP_
