#include "edge_agent_transport_http/jwt_cache.hpp"

#include <fstream>
#include <sstream>

namespace edge_agent_transport_http {

JwtCache::JwtCache(const std::string& path) : path_(path) {}

void JwtCache::set_path(const std::string& path) { path_ = path; }

void JwtCache::save(const std::string& at, const std::string& rt, int exp_s) {
  at_ = at;
  rt_ = rt;
  auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::system_clock::now().time_since_epoch()).count();
  auto exp_ms = now_ms + static_cast<long long>(exp_s) * 1000;
  exp_ = std::chrono::steady_clock::now() + std::chrono::seconds(exp_s);
  if (path_.empty()) return;
  std::ofstream ofs(path_, std::ios::trunc);
  if (!ofs.is_open()) return;
  ofs << "{\n"
      << "  \"access_token\": \"" << at_ << "\",\n"
      << "  \"refresh_token\": \"" << rt_ << "\",\n"
      << "  \"expires_at_unix_ms\": " << exp_ms << "\n"
      << "}\n";
}

static bool extract_str(const std::string& json, const std::string& key,
                        std::string* out) {
  std::string needle = "\"" + key + "\"";
  auto pos = json.find(needle);
  if (pos == std::string::npos) return false;
  auto colon = json.find(':', pos);
  if (colon == std::string::npos) return false;
  auto q1 = json.find('"', colon + 1);
  if (q1 == std::string::npos) return false;
  auto q2 = json.find('"', q1 + 1);
  if (q2 == std::string::npos) return false;
  *out = json.substr(q1 + 1, q2 - q1 - 1);
  return true;
}

static bool extract_int(const std::string& json, const std::string& key,
                        long long* out) {
  std::string needle = "\"" + key + "\"";
  auto pos = json.find(needle);
  if (pos == std::string::npos) return false;
  auto colon = json.find(':', pos);
  if (colon == std::string::npos) return false;
  size_t i = colon + 1;
  while (i < json.size() && (json[i] == ' ' || json[i] == '\n' ||
                             json[i] == '\r' || json[i] == '\t')) {
    ++i;
  }
  size_t j = i;
  bool any = false;
  while (j < json.size() && ((json[j] >= '0' && json[j] <= '9') ||
                             json[j] == '-' || json[j] == '+')) {
    any = true;
    ++j;
  }
  if (!any) return false;
  try {
    *out = std::stoll(json.substr(i, j - i));
  } catch (...) {
    return false;
  }
  return true;
}

bool JwtCache::load() {
  if (path_.empty()) return false;
  std::ifstream ifs(path_);
  if (!ifs.is_open()) return false;
  std::stringstream ss;
  ss << ifs.rdbuf();
  std::string content = ss.str();
  std::string at, rt;
  long long exp_ms = 0;
  if (!extract_str(content, "access_token", &at)) return false;
  if (!extract_str(content, "refresh_token", &rt)) return false;
  if (!extract_int(content, "expires_at_unix_ms", &exp_ms)) return false;
  at_ = at;
  rt_ = rt;
  auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::system_clock::now().time_since_epoch()).count();
  long long remain_ms = exp_ms - now_ms;
  if (remain_ms < 0) remain_ms = 0;
  exp_ = std::chrono::steady_clock::now() +
         std::chrono::milliseconds(remain_ms);
  return true;
}

bool JwtCache::is_expired() const {
  return std::chrono::steady_clock::now() >=
         (exp_ - std::chrono::seconds(60));
}

}  // namespace edge_agent_transport_http