#ifndef EDGE_AGENT_TRANSPORT_HTTP__JWT_CACHE_HPP_
#define EDGE_AGENT_TRANSPORT_HTTP__JWT_CACHE_HPP_
#include <chrono>
#include <string>
namespace edge_agent_transport_http {
class JwtCache {
 public:
  JwtCache() = default;
  explicit JwtCache(const std::string& path);
  void set_path(const std::string& path);
  void save(const std::string& at, const std::string& rt, int exp_s);
  bool load();
  std::string access_token() const { return at_; }
  std::string refresh_token() const { return rt_; }
  bool is_expired() const;
 private:
  std::string path_;
  std::string at_;
  std::string rt_;
  std::chrono::steady_clock::time_point exp_;
};
}  // namespace
#endif  // JWT_CACHE_HPP_
