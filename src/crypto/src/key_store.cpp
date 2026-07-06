// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "crypto/key_store.hpp"

#include <fstream>
#include <sstream>
#include <vector>

#include "crypto/hex.hpp"

namespace crypto {

std::string KeyStore::generate_key() {
  const Key key = AesGcmCipher::random_key();
  // key_id = 16 字节随机 (独立于密钥本身) 的 hex。
  const Iv id_bytes = AesGcmCipher::random_iv();
  std::string key_id = to_hex(id_bytes.data(), id_bytes.size());
  keys_[key_id] = key;
  return key_id;
}

bool KeyStore::has(const std::string& key_id) const {
  return keys_.find(key_id) != keys_.end();
}

std::optional<Key> KeyStore::get(const std::string& key_id) const {
  auto it = keys_.find(key_id);
  if (it == keys_.end()) return std::nullopt;
  return it->second;
}

bool KeyStore::save(const std::string& path) const {
  std::ofstream f(path, std::ios::trunc);
  if (!f) return false;
  for (const auto& kv : keys_) {
    f << kv.first << ' ' << to_hex(kv.second.data(), kv.second.size()) << '\n';
  }
  return static_cast<bool>(f);
}

bool KeyStore::load(const std::string& path) {
  std::ifstream f(path);
  if (!f) return false;
  std::string line;
  while (std::getline(f, line)) {
    std::istringstream iss(line);
    std::string key_id, key_hex;
    if (!(iss >> key_id >> key_hex)) continue;
    std::vector<uint8_t> bytes;
    if (!from_hex(key_hex, &bytes) || bytes.size() != kKeyBytes) continue;
    Key k{};
    std::copy(bytes.begin(), bytes.end(), k.begin());
    keys_[key_id] = k;
  }
  return true;
}

}  // namespace crypto
