#ifndef EDGE_AGENT_TRANSPORT_HTTP__CERT_MANAGER_HPP_
#define EDGE_AGENT_TRANSPORT_HTTP__CERT_MANAGER_HPP_
#include <string>
namespace edge_agent_transport_http {
class CertManager {
 public:
  CertManager();
  void set_paths(const std::string& cert, const std::string& key);
  void set_device_sn(const std::string& sn);
  std::string ensure_private_key();
  std::string generate_csr() const;
  void save_cert(const std::string& path, const std::string& pem);
  std::string cert_path() const { return cert_path_; }
  std::string key_path() const { return key_path_; }
 private:
  std::string cert_path_;
  std::string key_path_;
  std::string device_sn_ = "spacebox_001";
};
}  // namespace
#endif  // CERT_MANAGER_HPP_
