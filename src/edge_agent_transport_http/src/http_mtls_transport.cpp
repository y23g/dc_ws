// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "edge_agent_transport_http/http_mtls_transport.hpp"

#include <curl/curl.h>

#include <cctype>
#include <cstdio>
#include <filesystem>
#include <sstream>
#include <string>
#include <utility>

#include "edge_agent_transport_http/cert_manager.hpp"
#include "edge_agent_transport_http/jwt_cache.hpp"

namespace edge_agent_transport_http {
namespace {

namespace fs = std::filesystem;

size_t WriteCallback(void* contents, size_t size, size_t nmemb, void* userp) {
  auto* out = static_cast<std::string*>(userp);
  out->append(static_cast<const char*>(contents), size * nmemb);
  return size * nmemb;
}

bool Exists(const std::string& path) {
  return !path.empty() && fs::exists(fs::path(path));
}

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

std::string JsonGetString(const std::string& json, const std::string& key) {
  const std::string needle = "\"" + key + "\"";
  auto pos = json.find(needle);
  if (pos == std::string::npos) return "";
  pos = json.find(':', pos + needle.size());
  if (pos == std::string::npos) return "";
  auto q1 = json.find('"', pos + 1);
  if (q1 == std::string::npos) return "";
  std::string result;
  bool escaped = false;
  for (size_t i = q1 + 1; i < json.size(); ++i) {
    const char c = json[i];
    if (escaped) {
      switch (c) {
        case 'n': result.push_back('\n'); break;
        case 'r': result.push_back('\r'); break;
        case 't': result.push_back('\t'); break;
        default: result.push_back(c); break;
      }
      escaped = false;
    } else if (c == '\\') {
      escaped = true;
    } else if (c == '"') {
      return result;
    } else {
      result.push_back(c);
    }
  }
  return "";
}

int JsonGetInt(const std::string& json, const std::string& key) {
  const std::string needle = "\"" + key + "\"";
  auto pos = json.find(needle);
  if (pos == std::string::npos) return 0;
  pos = json.find(':', pos + needle.size());
  if (pos == std::string::npos) return 0;
  size_t start = pos + 1;
  while (start < json.size() && std::isspace(static_cast<unsigned char>(json[start]))) {
    ++start;
  }
  size_t end = start;
  while (end < json.size() &&
         (std::isdigit(static_cast<unsigned char>(json[end])) ||
          json[end] == '-' || json[end] == '+')) {
    ++end;
  }
  try {
    return std::stoi(json.substr(start, end - start));
  } catch (...) {
    return 0;
  }
}

std::vector<uint32_t> JsonGetUintArray(const std::string& json,
                                       const std::string& key) {
  std::vector<uint32_t> result;
  const std::string needle = "\"" + key + "\"";
  auto pos = json.find(needle);
  if (pos == std::string::npos) pos = 0;
  auto start = json.find('[', pos);
  auto end = json.find(']', start);
  if (start == std::string::npos || end == std::string::npos) return result;
  std::string body = json.substr(start + 1, end - start - 1);
  std::stringstream ss(body);
  std::string token;
  while (std::getline(ss, token, ',')) {
    try {
      result.push_back(static_cast<uint32_t>(std::stoul(token)));
    } catch (...) {
    }
  }
  return result;
}

}  // namespace

class HttpMtlsTransport::Impl {
 public:
  explicit Impl(std::string base_url)
      : base_url_(std::move(base_url)), curl_(curl_easy_init(), &curl_easy_cleanup) {
    if (!base_url_.empty() && base_url_.back() == '/') {
      base_url_.pop_back();
    }
    curl_global_init(CURL_GLOBAL_DEFAULT);
  }

  std::string base_url_;
  std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl_;
  CertManager cert_mgr_;
  JwtCache jwt_cache_;
  std::string ca_cert_path_;
  std::string device_sn_ = "ZING001";
  std::string device_type_ = "SPACE_BOX";
  std::string fw_ver_ = "dev";
  std::string operator_id_ = "operator001";
  std::string device_secret_;
  std::string current_token_;

  bool EnsureTokenLoaded() {
    if (!current_token_.empty() && !jwt_cache_.is_expired()) return true;
    if (jwt_cache_.load() && !jwt_cache_.access_token().empty() &&
        !jwt_cache_.is_expired()) {
      current_token_ = jwt_cache_.access_token();
      return true;
    }
    const auto refreshed = RefreshToken();
    return refreshed.ok;
  }

  edge_agent_core::OperatorJwtResult RefreshToken() {
    edge_agent_core::OperatorJwtResult result;
    if (!jwt_cache_.load() || jwt_cache_.refresh_token().empty()) {
      result.error = "no refresh token";
      return result;
    }
    const std::string body =
        "{\"refresh_token\":" + JsonString(jwt_cache_.refresh_token()) + "}";
    std::string response;
    const long code = Request("POST", "/api/v1/auth/refresh-operator-jwt",
                              body, false, true, &response);
    if (code < 200 || code >= 300) {
      result.error = "refresh_operator_jwt HTTP " + std::to_string(code) +
                     " " + response;
      return result;
    }
    result.ok = true;
    result.access_token = JsonGetString(response, "access_token");
    result.refresh_token = JsonGetString(response, "refresh_token");
    result.expires_in_s = JsonGetInt(response, "expires_in");
    current_token_ = result.access_token;
    jwt_cache_.save(result.access_token, result.refresh_token,
                    result.expires_in_s);
    return result;
  }

  void ApplyCommonCurlOptions(std::string* response, bool use_auth,
                              bool use_mtls) {
    curl_easy_reset(curl_.get());
    curl_easy_setopt(curl_.get(), CURLOPT_WRITEFUNCTION, WriteCallback);
    curl_easy_setopt(curl_.get(), CURLOPT_WRITEDATA, response);
    curl_easy_setopt(curl_.get(), CURLOPT_TIMEOUT, 30L);
    curl_easy_setopt(curl_.get(), CURLOPT_FOLLOWLOCATION, 0L);
    if (Exists(ca_cert_path_)) {
      curl_easy_setopt(curl_.get(), CURLOPT_CAINFO, ca_cert_path_.c_str());
    }
    if (use_mtls && Exists(cert_mgr_.cert_path()) && Exists(cert_mgr_.key_path())) {
      curl_easy_setopt(curl_.get(), CURLOPT_SSLCERT, cert_mgr_.cert_path().c_str());
      curl_easy_setopt(curl_.get(), CURLOPT_SSLKEY, cert_mgr_.key_path().c_str());
    }
    (void)use_auth;
  }

  long Request(const std::string& method, const std::string& path,
               const std::string& body, bool use_auth, bool use_mtls,
               std::string* response) {
    if (use_auth) EnsureTokenLoaded();
    ApplyCommonCurlOptions(response, use_auth, use_mtls);
    const std::string url = base_url_ + path;
    curl_easy_setopt(curl_.get(), CURLOPT_URL, url.c_str());
    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/json");
    if (use_auth && !current_token_.empty()) {
      headers = curl_slist_append(
          headers, ("Authorization: Bearer " + current_token_).c_str());
    }
    curl_easy_setopt(curl_.get(), CURLOPT_HTTPHEADER, headers);
    if (method == "POST") {
      curl_easy_setopt(curl_.get(), CURLOPT_POST, 1L);
      curl_easy_setopt(curl_.get(), CURLOPT_POSTFIELDS, body.c_str());
      curl_easy_setopt(curl_.get(), CURLOPT_POSTFIELDSIZE,
                       static_cast<long>(body.size()));
    } else if (method == "PUT") {
      curl_easy_setopt(curl_.get(), CURLOPT_CUSTOMREQUEST, "PUT");
      curl_easy_setopt(curl_.get(), CURLOPT_POSTFIELDS, body.c_str());
      curl_easy_setopt(curl_.get(), CURLOPT_POSTFIELDSIZE,
                       static_cast<long>(body.size()));
    } else if (method == "GET") {
      curl_easy_setopt(curl_.get(), CURLOPT_HTTPGET, 1L);
    } else {
      curl_easy_setopt(curl_.get(), CURLOPT_CUSTOMREQUEST, method.c_str());
    }
    const CURLcode res = curl_easy_perform(curl_.get());
    long code = 0;
    curl_easy_getinfo(curl_.get(), CURLINFO_RESPONSE_CODE, &code);
    if (headers) curl_slist_free_all(headers);
    return res == CURLE_OK ? code : -1;
  }

  long MultipartUpload(const std::string& session_id, uint32_t chunk_index,
                       uint32_t total_chunks, const std::string& chunk_sha256,
                       const std::vector<std::byte>& data,
                       std::string* response) {
    EnsureTokenLoaded();
    ApplyCommonCurlOptions(response, true, true);
    const std::string url =
        base_url_ + "/api/v1/sessions/" + session_id + "/upload";
    curl_easy_setopt(curl_.get(), CURLOPT_URL, url.c_str());
    curl_mime* mime = curl_mime_init(curl_.get());
    auto add_text = [&](const char* name, const std::string& value) {
      curl_mimepart* part = curl_mime_addpart(mime);
      curl_mime_name(part, name);
      curl_mime_data(part, value.c_str(), CURL_ZERO_TERMINATED);
    };
    add_text("chunk_index", std::to_string(chunk_index));
    add_text("total_chunks", std::to_string(total_chunks));
    add_text("chunk_sha256", chunk_sha256);
    curl_mimepart* file_part = curl_mime_addpart(mime);
    curl_mime_name(file_part, "data");
    curl_mime_filename(file_part,
                       ("chunk_" + std::to_string(chunk_index)).c_str());
    curl_mime_data(file_part, reinterpret_cast<const char*>(data.data()),
                   static_cast<curl_off_t>(data.size()));
    curl_easy_setopt(curl_.get(), CURLOPT_MIMEPOST, mime);
    struct curl_slist* headers = nullptr;
    if (!current_token_.empty()) {
      headers = curl_slist_append(
          headers, ("Authorization: Bearer " + current_token_).c_str());
      curl_easy_setopt(curl_.get(), CURLOPT_HTTPHEADER, headers);
    }
    curl_easy_setopt(curl_.get(), CURLOPT_TIMEOUT, 120L);
    const CURLcode res = curl_easy_perform(curl_.get());
    long code = 0;
    curl_easy_getinfo(curl_.get(), CURLINFO_RESPONSE_CODE, &code);
    if (headers) curl_slist_free_all(headers);
    curl_mime_free(mime);
    return res == CURLE_OK ? code : -1;
  }
};

HttpMtlsTransport::HttpMtlsTransport(const std::string& base_url)
    : pimpl_(std::make_unique<Impl>(base_url)) {}

HttpMtlsTransport::~HttpMtlsTransport() = default;

void HttpMtlsTransport::set_ca_cert_path(const std::string& path) {
  pimpl_->ca_cert_path_ = path;
}

void HttpMtlsTransport::set_device_identity(
    const std::string& device_sn, const std::string& device_type,
    const std::string& firmware_version, const std::string& operator_id) {
  if (!device_sn.empty()) pimpl_->device_sn_ = device_sn;
  if (!device_type.empty()) pimpl_->device_type_ = device_type;
  if (!firmware_version.empty()) pimpl_->fw_ver_ = firmware_version;
  if (!operator_id.empty()) pimpl_->operator_id_ = operator_id;
  pimpl_->cert_mgr_.set_device_sn(pimpl_->device_sn_);
}

void HttpMtlsTransport::set_device_secret(const std::string& device_secret) {
  pimpl_->device_secret_ = device_secret;
}

edge_agent_core::RegisterResult HttpMtlsTransport::register_device(
    const edge_agent_core::RegisterRequest& req) {
  edge_agent_core::DeviceCredentials cred;
  cred.device_sn = req.sn.empty() ? pimpl_->device_sn_ : req.sn;
  cred.device_secret = pimpl_->device_secret_;
  cred.public_key_pem = req.public_key;
  const auto full = device_register(cred);
  edge_agent_core::RegisterResult out;
  out.ok = full.ok;
  out.device_cert = full.device_cert_pem;
  out.error = full.error;
  return out;
}

edge_agent_core::DeviceRegisterResult HttpMtlsTransport::device_register(
    const edge_agent_core::DeviceCredentials& cred) {
  edge_agent_core::DeviceRegisterResult result;
  const std::string sn = cred.device_sn.empty() ? pimpl_->device_sn_ : cred.device_sn;
  const std::string public_key =
      cred.public_key_pem.empty() ? pimpl_->cert_mgr_.ensure_private_key()
                                  : cred.public_key_pem;
  std::ostringstream body;
  body << "{"
       << "\"device_sn\":" << JsonString(sn) << ","
       << "\"device_type\":" << JsonString(pimpl_->device_type_) << ","
       << "\"fw_ver\":" << JsonString(pimpl_->fw_ver_) << ","
       << "\"public_key_pem\":" << JsonString(public_key) << ","
       << "\"operator_id\":" << JsonString(pimpl_->operator_id_);
  if (!cred.device_secret.empty()) {
    body << ",\"device_secret\":" << JsonString(cred.device_secret);
  }
  body << "}";
  std::string response;
  const long code = pimpl_->Request(
      "POST", "/api/v1/auth/device-register", body.str(), false, false, &response);
  if (code < 200 || code >= 300) {
    result.error = "device_register HTTP " + std::to_string(code) + " " + response;
    return result;
  }
  result.ok = true;
  result.device_id = JsonGetString(response, "device_id");
  if (result.device_id.empty()) result.device_id = sn;
  result.device_cert_pem = JsonGetString(response, "device_cert");
  if (result.device_cert_pem.empty()) {
    result.device_cert_pem = JsonGetString(response, "device_cert_pem");
  }
  result.access_token = JsonGetString(response, "access_token");
  result.refresh_token = JsonGetString(response, "refresh_token");
  result.expires_in_s = JsonGetInt(response, "expires_in");
  if (!result.device_cert_pem.empty()) {
    pimpl_->cert_mgr_.save_cert(pimpl_->cert_mgr_.cert_path(),
                                result.device_cert_pem);
  }
  if (!result.access_token.empty()) {
    pimpl_->current_token_ = result.access_token;
    pimpl_->jwt_cache_.save(result.access_token, result.refresh_token,
                            result.expires_in_s);
  }
  return result;
}

edge_agent_core::CertRotateResult HttpMtlsTransport::rotate_device_cert() {
  edge_agent_core::CertRotateResult result;
  const std::string body =
      "{\"csr_pem\":" + JsonString(pimpl_->cert_mgr_.generate_csr()) + "}";
  std::string response;
  const long code = pimpl_->Request(
      "POST", "/api/v1/devices/" + pimpl_->device_sn_ + "/rotate-cert",
      body, true, true, &response);
  if (code < 200 || code >= 300) {
    result.error = "rotate_device_cert HTTP " + std::to_string(code) +
                   " " + response;
    return result;
  }
  result.ok = true;
  result.new_cert_pem = JsonGetString(response, "device_cert");
  if (result.new_cert_pem.empty()) {
    result.new_cert_pem = JsonGetString(response, "device_cert_pem");
  }
  result.not_after = JsonGetString(response, "not_after");
  if (!result.new_cert_pem.empty()) {
    pimpl_->cert_mgr_.save_cert(pimpl_->cert_mgr_.cert_path(),
                                result.new_cert_pem);
  }
  return result;
}

edge_agent_core::OperatorJwtResult HttpMtlsTransport::refresh_operator_jwt() {
  return pimpl_->RefreshToken();
}

void HttpMtlsTransport::set_cert_paths(const std::string& cert,
                                       const std::string& key) {
  pimpl_->cert_mgr_.set_paths(cert, key);
}

void HttpMtlsTransport::set_jwt_cache_path(const std::string& path) {
  pimpl_->jwt_cache_.set_path(path);
  if (pimpl_->jwt_cache_.load()) {
    pimpl_->current_token_ = pimpl_->jwt_cache_.access_token();
  }
}

bool HttpMtlsTransport::heartbeat(
    const edge_agent_core::HeartbeatPayload& payload) {
  std::ostringstream body;
  body << "{"
       << "\"battery_pct\":" << static_cast<int>(payload.battery_pct) << ","
       << "\"tf_free_gb\":" << payload.storage_free_gb << ","
       << "\"storage_free_gb\":" << payload.storage_free_gb << ","
       << "\"signal_quality\":";
  auto sq = payload.sensor_status.find("signal_quality");
  body << (sq == payload.sensor_status.end() ? "0" : sq->second) << ","
       << "\"clock_drift_ns\":";
  auto drift = payload.sensor_status.find("clock_drift_ns");
  body << (drift == payload.sensor_status.end() ? "0" : drift->second) << ","
       << "\"cpu_pct\":" << payload.cpu_pct << ","
       << "\"mem_pct\":" << payload.mem_pct << ","
       << "\"ts_ns\":" << payload.ts_ns << ","
       << "\"sensor_status\":{";
  bool first = true;
  for (const auto& kv : payload.sensor_status) {
    if (!first) body << ",";
    first = false;
    body << JsonString(kv.first) << ":" << JsonString(kv.second);
  }
  body << "}}";
  std::string response;
  long code = pimpl_->Request(
      "PUT", "/api/v1/devices/" + pimpl_->device_sn_ + "/heartbeat",
      body.str(), true, true, &response);
  if (code == 401 && pimpl_->RefreshToken().ok) {
    code = pimpl_->Request(
        "PUT", "/api/v1/devices/" + pimpl_->device_sn_ + "/heartbeat",
        body.str(), true, true, &response);
  }
  return code >= 200 && code < 300;
}

std::string HttpMtlsTransport::create_session(
    const edge_agent_core::Session& session) {
  std::ostringstream devices;
  devices << "[";
  for (size_t i = 0; i < session.meta.devices.size(); ++i) {
    if (i != 0) devices << ",";
    devices << JsonString(session.meta.devices[i]);
  }
  if (session.meta.devices.empty()) {
    devices << JsonString(pimpl_->device_sn_);
  }
  devices << "]";
  std::ostringstream body;
  body << "{"
       << "\"session_id\":" << JsonString(session.session_id) << ","
       << "\"local_session_id\":" << JsonString(session.session_id) << ","
       << "\"operator_id\":" << JsonString(session.meta.operator_id) << ","
       << "\"operator_name\":" << JsonString(session.meta.operator_id) << ","
       << "\"scene\":" << JsonString(session.meta.scene) << ","
       << "\"scene_label\":" << JsonString(session.meta.scene) << ","
       << "\"devices\":" << devices.str() << ","
       << "\"device_sns\":" << devices.str() << ","
       << "\"start_ts\":" << session.meta.start_ts_ns << ","
       << "\"start_ts_ns\":" << session.meta.start_ts_ns
       << "}";
  std::string response;
  const long code = pimpl_->Request("POST", "/api/v1/sessions", body.str(),
                                    true, true, &response);
  if (code < 200 || code >= 300) return "";
  std::string cloud_id = JsonGetString(response, "session_id");
  if (cloud_id.empty()) cloud_id = JsonGetString(response, "cloud_session_id");
  return cloud_id.empty() ? session.session_id : cloud_id;
}

bool HttpMtlsTransport::update_session(
    const std::string& cloud_session_id,
    const edge_agent_core::SessionUpdate& update) {
  std::ostringstream body;
  body << "{"
       << "\"status\":" << JsonString(update.status) << ","
       << "\"end_ts_ns\":" << update.end_ts_ns << ","
       << "\"duration_s\":" << update.duration_s << ","
       << "\"notes\":" << JsonString(update.notes)
       << "}";
  std::string response;
  const long code = pimpl_->Request(
      "PUT", "/api/v1/sessions/" + cloud_session_id, body.str(),
      true, true, &response);
  return code >= 200 && code < 300;
}

edge_agent_core::ChunkResult HttpMtlsTransport::upload_chunk(
    const std::string& session_id, uint32_t chunk_index, uint32_t total_chunks,
    const std::string& chunk_sha256, const std::vector<std::byte>& data) {
  edge_agent_core::ChunkResult result;
  result.chunk_index = chunk_index;
  std::string response;
  long code = pimpl_->MultipartUpload(session_id, chunk_index, total_chunks,
                                      chunk_sha256, data, &response);
  if (code == 401 && pimpl_->RefreshToken().ok) {
    code = pimpl_->MultipartUpload(session_id, chunk_index, total_chunks,
                                   chunk_sha256, data, &response);
  }
  result.ok = code >= 200 && code < 300;
  if (!result.ok) {
    result.error = "upload_chunk HTTP " + std::to_string(code) + " " + response;
  }
  return result;
}

std::vector<uint32_t> HttpMtlsTransport::get_received_chunks(
    const std::string& session_id) {
  std::string response;
  const long code = pimpl_->Request(
      "GET", "/api/v1/sessions/" + session_id + "/received-chunks",
      "", true, true, &response);
  if (code < 200 || code >= 300) return {};
  auto chunks = JsonGetUintArray(response, "chunks");
  if (chunks.empty()) chunks = JsonGetUintArray(response, "received_chunks");
  return chunks;
}

edge_agent_core::SessionSummary HttpMtlsTransport::complete(
    const std::string& session_id, const std::string& file_sha256) {
  edge_agent_core::SessionSummary summary;
  const std::string body =
      "{\"file_sha256\":" + JsonString(file_sha256) + "}";
  std::string response;
  const long code = pimpl_->Request(
      "POST", "/api/v1/sessions/" + session_id + "/complete",
      body, true, true, &response);
  if (code >= 200 && code < 300) {
    summary.session_id = session_id;
  }
  return summary;
}

bool HttpMtlsTransport::post_alert(
    const edge_agent_core::AlertPayload& alert) {
  std::ostringstream body;
  body << "{"
       << "\"device_id\":" << JsonString(pimpl_->device_sn_) << ","
       << "\"alert_type\":" << JsonString(alert.alert_type) << ","
       << "\"severity\":" << JsonString(alert.severity) << ","
       << "\"message\":" << JsonString(alert.message) << ","
       << "\"ts_ns\":" << alert.ts_ns
       << "}";
  std::string response;
  const long code = pimpl_->Request("POST", "/api/v1/alerts", body.str(),
                                    true, true, &response);
  return code >= 200 && code < 300;
}

bool HttpMtlsTransport::sync_operators(const std::string& request_body,
                                       std::string* response_body) {
  std::string response;
  const long code = pimpl_->Request("POST", "/api/v1/operators/sync",
                                    request_body, true, true, &response);
  if (response_body != nullptr) {
    *response_body = response.empty() ? ("HTTP " + std::to_string(code))
                                      : response;
  }
  return code >= 200 && code < 300;
}

}  // namespace edge_agent_transport_http
