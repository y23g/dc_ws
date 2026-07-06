// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 软件 KMS 密钥管理 (S07)。
// 注意: 生产环境密钥应由 HSM/主密钥封装; 此处明文落盘仅为开发用 (见类注释)。
#ifndef CRYPTO__KEY_STORE_HPP_
#define CRYPTO__KEY_STORE_HPP_

#include <optional>
#include <string>
#include <unordered_map>

#include "crypto/aes_gcm.hpp"

namespace crypto {

class KeyStore {
 public:
  /// 生成一把 256-bit 密钥, 返回 key_id (hex)。
  std::string generate_key();

  bool has(const std::string& key_id) const;
  std::optional<Key> get(const std::string& key_id) const;
  size_t size() const { return keys_.size(); }

  /// 持久化/加载 (hex 行: "<key_id> <key_hex>")。生产应改为封装存储。
  bool save(const std::string& path) const;
  bool load(const std::string& path);

 private:
  std::unordered_map<std::string, Key> keys_;
};

}  // namespace crypto

#endif  // CRYPTO__KEY_STORE_HPP_
