// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "edge_agent_transport_http/http_mtls_transport.hpp"

#include <curl/curl.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rsa.h>

#include <chrono>
#include <fstream>
#include <sstream>
#include <thread>

#include "edge_agent_core/types.hpp"

#include "edge_agent_transport_http/cert_manager.hpp"
#include "edge_agent_transport_http/jwt_cache.hpp"

namespace edge_agent_transport_http {

static size_t write_cb(void* contents, size_t size, size_t nmemb, void* userp) {
  auto* buf = static_cast<std::string*>(userp);
  buf->append(static_cast<char*>(contents), size * nmemb);
  return size * nmemb;
}

static long http_post(CURL* curl, const std::string& url,
                     const std::string& json_body,
                     const std::string& token,
                     std::string* response) {
  curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
  curl_easy_setopt(curl, CURLOPT_POST, 1L);
  curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(json_body.size()));
  curl_easy_setopt(curl, CURLOPT_POSTFIELDS, json_body.c_str());
  struct curl_slist* hdrs = nullptr;
  hdrs = curl_slist_append(hdrs, "Content-Type: application/json");
  if (!token.empty()) {
    hdrs = curl_slist_append(hdrs, ("Authorization: Bearer " + token).c_str());
  }
  curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdrs);
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, response);
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
  CURLcode res = curl_easy_perform(curl);
  long code = 0;
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
  if (hdrs) curl_slist_free_all(hdrs);
  return res == CURLE_OK ? code : -1;
}

static long http_multipart(CURL* curl, const std::string& url,
                          const std::string& token,
                          uint32_t chunk_index,
                          uint32_t total_chunks,
                          const std::string& sha256_hex,
                          const std::vector<std::byte>& data,
                          std::string* response) {
  curl_easy_reset(curl);
  curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
  curl_mime* mime = nullptr;
  curl_mimepart* part = nullptr;
  mime = curl_mime_init(curl);
  part = curl_mime_addpart(mime);
  curl_mime_name(part, "chunk_index");
  curl_mime_data(part, std::to_string(chunk_index).c_str(), CURL_ZERO_TERMINATED);
  part = curl_mime_addpart(mime);
  curl_mime_name(part, "total_chunks");
  curl_mime_data(part, std::to_string(total_chunks).c_str(), CURL_ZERO_TERMINATED);
  part = curl_mime_addpart(mime);
  curl_mime_name(part, "chunk_sha256");
  curl_mime_data(part, sha256_hex.c_str(), CURL_ZERO_TERMINATED);
  part = curl_mime_addpart(mime);
  curl_mime_name(part, "data");
  curl_mime_data(part, reinterpret_cast<const char*>(data.data()),
                 static_cast<long>(data.size()));
  curl_easy_setopt(curl, CURLOPT_MIMEPOST, mime);
  struct curl_slist* hdrs = nullptr;
  if (!token.empty()) {
    hdrs = curl_slist_append(hdrs, ("Authorization: Bearer " + token).c_str());
  }
  curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdrs);
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, response);
  CURLcode res = curl_easy_perform(curl);
  long code = 0;
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
  if (mime) curl_mime_free(mime);
  if (hdrs) curl_slist_free_all(hdrs);
  return res == CURLE_OK ? code : -1;
}

static std::string json_str(const std::string& json, const char* key) {
  std::string k = std::string("\"") + key + "\"";
  auto pos = json.find(k);
  if (pos == std::string::npos) return "";
  auto p2 = json.find(':', pos);
  if (p2 == std::string::npos) return "";
  auto p3 = json.find('"', p2 + 1);
  if (p3 == std::string::npos) return "";
  auto p4 = json.find('"', p3 + 1);
  if (p4 == std::string::npos) return "";
  return json.substr(p3 + 1, p4 - p3 - 1);
}

static int json_int(const std::string& json, const char* key) {
  auto s = json_str(json, key);
  return s.empty() ? 0 : std::stoi(s);
}

class HttpMtlsTransport::Impl {
 public:
  Impl(const std::string& base_url)
      : base_url_(base_url), curl_(curl_easy_init(), &curl_easy_cleanup) {}
  ~Impl() = default;
  std::string base_url_;
  std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl_;
  CertManager cert_mgr_;
  JwtCache jwt_cache_;
  std::string device_id_;
  std::string current_token_;

  long post_json(const std::string& path, const std::string& body, std::string* out) {
    return http_post(curl_.get(), base_url_ + path, body, current_token_, out);
  }
};

HttpMtlsTransport::HttpMtlsTransport(const std::string& base_url)
    : pimpl_(std::make_unique<Impl>(base_url)) {}
HttpMtlsTransport::~HttpMtlsTransport() = default;

// 兼容旧 IF-23 接口 (无 mTLS, 仅用于测试环境模拟)
edge_agent_core::RegisterResult HttpMtlsTransport::register_device(
    const edge_agent_core::RegisterRequest& req) {
  // 转发到新的 X.509 流程: 把旧 RegisterRequest 转成 DeviceCredentials
  edge_agent_core::DeviceCredentials to_send;
  to_send.device_sn = req.sn;
  to_send.device_secret = "old_if23_no_secret";  // 测试路径
  to_send.public_key_pem = req.public_key;
  auto r = device_register(to_send);
  edge_agent_core::RegisterResult out;
  out.ok = r.ok;
  out.device_cert = r.device_cert_pem;
  out.error = r.error;
  return out;
}

edge_agent_core::DeviceRegisterResult HttpMtlsTransport::device_register(
    const edge_agent_core::DeviceCredentials& cred) {
  std::ostringstream body;
  body << "{\"device_sn\":\"" << cred.device_sn
       << "\",\"device_secret\":\"" << cred.device_secret
       << "\",\"device_type\":\"SPACE_BOX\",\"fw_ver\":\"0.1.0\","
       << "\"public_key_pem\":\"" << cred.public_key_pem << "\","
       << "\"operator_id\":\"" << cred.device_sn << "\","
       << "\"operator_jwt_request\":true}";
  std::string resp;
  long code = pimpl_->post_json("/api/v1/auth/device-register", body.str(), &resp);
  edge_agent_core::DeviceRegisterResult r;
  if (code == 200) {
    r.ok = true;
    r.device_id = json_str(resp, "device_id");
    r.device_cert_pem = json_str(resp, "device_cert_pem");
    r.access_token = json_str(resp, "access_token");
    r.refresh_token = json_str(resp, "refresh_token");
    r.expires_in_s = json_int(resp, "expires_in");
    pimpl_->device_id_ = r.device_id;
    pimpl_->current_token_ = r.access_token;
    pimpl_->jwt_cache_.save(r.access_token, r.refresh_token, r.expires_in_s);
    pimpl_->cert_mgr_.save_cert(pimpl_->cert_mgr_.cert_path(), r.device_cert_pem);
  } else {
    r.error = "device_register HTTP " + std::to_string(code);
  }
  return r;
}

edge_agent_core::CertRotateResult HttpMtlsTransport::rotate_device_cert() {
  auto csr = pimpl_->cert_mgr_.generate_csr();
  std::ostringstream body;
  body << "{\"csr_pem\":\"" << csr << "\"}";
  std::string resp;
  long code = pimpl_->post_json(
      "/api/v1/devices/" + pimpl_->device_id_ + "/rotate-cert", body.str(), &resp);
  edge_agent_core::CertRotateResult r;
  if (code == 200) {
    r.ok = true;
    r.new_cert_pem = json_str(resp, "device_cert_pem");
    r.not_after = json_str(resp, "cert_not_after");
    pimpl_->cert_mgr_.save_cert(pimpl_->cert_mgr_.cert_path(), r.new_cert_pem);
  } else {
    r.error = "rotate_device_cert HTTP " + std::to_string(code);
  }
  return r;
}

edge_agent_core::OperatorJwtResult HttpMtlsTransport::refresh_operator_jwt() {
  auto rt = pimpl_->jwt_cache_.refresh_token();
  std::ostringstream body;
  body << "{\"refresh_token\":\"" << rt << "\"}";
  std::string resp;
  long code = pimpl_->post_json("/api/v1/auth/refresh-operator-jwt", body.str(), &resp);
  edge_agent_core::OperatorJwtResult r;
  if (code == 200) {
    r.ok = true;
    r.access_token = json_str(resp, "access_token");
    r.refresh_token = json_str(resp, "refresh_token");
    r.expires_in_s = json_int(resp, "expires_in");
    pimpl_->current_token_ = r.access_token;
    pimpl_->jwt_cache_.save(r.access_token, r.refresh_token, r.expires_in_s);
  } else {
    r.error = "refresh_operator_jwt HTTP " + std::to_string(code);
  }
  return r;
}

void HttpMtlsTransport::set_cert_paths(const std::string& cp, const std::string& kp) {
  pimpl_->cert_mgr_.set_paths(cp, kp);
}
void HttpMtlsTransport::set_jwt_cache_path(const std::string& p) {
  pimpl_->jwt_cache_.set_path(p);
}

bool HttpMtlsTransport::heartbeat(const edge_agent_core::HeartbeatPayload& payload) {
  std::ostringstream body;
  body << "{\"battery_pct\":" << int(payload.battery_pct)
       << ",\"storage_free_gb\":" << payload.storage_free_gb
       << ",\"cpu_pct\":" << payload.cpu_pct
       << ",\"mem_pct\":" << payload.mem_pct << ",\"sensor_status\":{";
  bool first = true;
  for (auto& kv : payload.sensor_status) {
    if (!first) body << ",";
    body << "\"" << kv.first << "\":\"" << kv.second << "\"";
    first = false;
  }
  body << "},\"ts_ns\":" << payload.ts_ns << "}";
  std::string resp;
  long code = pimpl_->post_json(
      "/api/v1/devices/" + pimpl_->device_id_ + "/heartbeat", body.str(), &resp);
  if (code == 401) {
    if (refresh_operator_jwt().ok) {
      code = pimpl_->post_json(
          "/api/v1/devices/" + pimpl_->device_id_ + "/heartbeat", body.str(), &resp);
    }
  }
  return code == 200;
}

std::string HttpMtlsTransport::create_session(const edge_agent_core::Session& s) {
  std::ostringstream body;
  body << "{\"local_session_id\":\"" << s.session_id << "\""
       << ",\"operator_id\":\"" << s.meta.operator_id << "\""
       << ",\"operator_name\":\"" << s.operator_name << "\""
       << ",\"scene_label\":\"" << s.meta.scene << "\""
       << ",\"device_sns\":[\"" << (s.meta.devices.empty() ? "" : s.meta.devices.front()) << "\"]"
       << ",\"start_ts_ns\":" << s.meta.start_ts_ns;
  std::string resp;
  long code = pimpl_->post_json("/api/v1/sessions", body.str(), &resp);
  return (code == 200) ? json_str(resp, "cloud_session_id") : "";
}

bool HttpMtlsTransport::update_session(const std::string& cloud_session_id,
                                        const edge_agent_core::SessionUpdate& u) {
  std::ostringstream body;
  body << "{\"status\":\"" << u.status << "\""
       << ",\"end_ts_ns\":" << u.end_ts_ns
       << ",\"duration_s\":" << u.duration_s << ",\"notes\":\"" << u.notes << "\"";
  std::string resp;
  long code = pimpl_->post_json(
      "/api/v1/sessions/" + cloud_session_id, body.str(), &resp);
  return code == 200;
}

edge_agent_core::ChunkResult HttpMtlsTransport::upload_chunk(
    const std::string& session_id, uint32_t idx, uint32_t total,
    const std::string& sha256_hex, const std::vector<std::byte>& data) {
  std::string resp;
  long code = http_multipart(
      pimpl_->curl_.get(),
      pimpl_->base_url_ + "/api/v1/sessions/" + session_id + "/upload",
      pimpl_->current_token_, idx, total, sha256_hex, data, &resp);
  if (code == 401) {
    if (refresh_operator_jwt().ok) {
      code = http_multipart(
          pimpl_->curl_.get(),
          pimpl_->base_url_ + "/api/v1/sessions/" + session_id + "/upload",
          pimpl_->current_token_, idx, total, sha256_hex, data, &resp);
    }
  }
  edge_agent_core::ChunkResult r;
  r.ok = (code == 200);
  r.chunk_index = idx;
  if (!r.ok) r.error = "upload_chunk HTTP " + std::to_string(code);
  return r;
}

std::vector<uint32_t> HttpMtlsTransport::get_received_chunks(const std::string& session_id) {
  std::string resp;
  std::vector<uint32_t> result;
  long code = pimpl_->post_json(
      "/api/v1/sessions/" + session_id + "/received-chunks", "{}", &resp);
  if (code != 200) return result;
  auto start = resp.find('[');
  auto end = resp.find(']', start);
  if (start == std::string::npos) return result;
  std::string nums = resp.substr(start + 1, end - start - 1);
  size_t pos = 0;
  while (pos < nums.size()) {
    auto cpos = nums.find(',', pos);
    std::string tok = (cpos == std::string::npos) ? nums.substr(pos) : nums.substr(pos, cpos - pos);
    while (!tok.empty() && (tok.front() == ' ' || tok.front() == '\n')) tok.erase(tok.begin());
    if (!tok.empty())
      result.push_back(static_cast<uint32_t>(std::stoul(tok)));
    if (cpos == std::string::npos) break;
    pos = cpos + 1;
  }
  return result;
}

edge_agent_core::SessionSummary HttpMtlsTransport::complete(
    const std::string& session_id, const std::string& sha256_hex) {
  std::ostringstream body;
  body << "{\"file_sha256\":\"" << sha256_hex << "\"";
  std::string resp;
  long code = pimpl_->post_json(
      "/api/v1/sessions/" + session_id + "/complete", body.str(), &resp);
  edge_agent_core::SessionSummary s;
  if (code == 200) s.session_id = json_str(resp, "session_id");
  return s;
}

bool HttpMtlsTransport::post_alert(const edge_agent_core::AlertPayload& a) {
  std::ostringstream body;
  body << "{\"device_id\":\"" << pimpl_->device_id_ << "\""
       << ",\"alert_type\":\"" << a.alert_type << "\""
       << ",\"severity\":\"" << a.severity << "\""
       << ",\"message\":\"" << a.message << "\""
       << ",\"ts_ns\":" << a.ts_ns << "}";
  std::string resp;
  long code = pimpl_->post_json("/api/v1/alerts", body.str(), &resp);
  return code == 200;
}

}  // namespace edge_agent_transport_http
