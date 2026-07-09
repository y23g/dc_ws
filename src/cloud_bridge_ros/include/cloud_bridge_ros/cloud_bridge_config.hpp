#ifndef CLOUD_BRIDGE_ROS__CLOUD_BRIDGE_CONFIG_HPP_
#define CLOUD_BRIDGE_ROS__CLOUD_BRIDGE_CONFIG_HPP_

#include <cstddef>
#include <string>

#include "edge_agent_core/transport.hpp"
#include "edge_agent_transport_http/http_mtls_transport.hpp"
#include "rclcpp/rclcpp.hpp"

namespace cloud_bridge_ros {

struct CloudBridgeConfig {
  std::string config_path = "/etc/zing1/cloud_bridge.yaml";
  std::string base_url = "https://192.168.1.106:8443";
  std::string device_sn = "ZING001";
  std::string device_type = "SPACE_BOX";
  std::string fw_ver = "dev";
  std::string operator_id = "operator001";
  std::string device_secret;
  std::string scene_label = "实采";
  std::string mcap_root = "/home/rpdzkj/mcap_records";
  std::string ca_cert = "/var/lib/zing1/certs/zing1-ca.crt";
  std::string cert_path = "/var/lib/zing1/certs/device.crt";
  std::string key_path = "/var/lib/zing1/certs/device.key";
  std::string jwt_cache = "/var/lib/zing1/jwt_cache.json";
  std::string pending_db = "/var/lib/zing1/pending_uploads.db";
  size_t chunk_size_bytes = 16ull * 1024 * 1024;
  int heartbeat_interval_seconds = 300;
};

CloudBridgeConfig LoadCloudBridgeConfig(rclcpp::Node* node);

std::shared_ptr<edge_agent_transport_http::HttpMtlsTransport>
CreateHttpTransport(const CloudBridgeConfig& config);

}  // namespace cloud_bridge_ros

#endif  // CLOUD_BRIDGE_ROS__CLOUD_BRIDGE_CONFIG_HPP_
