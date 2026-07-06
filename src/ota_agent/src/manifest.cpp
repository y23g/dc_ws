// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "ota_agent/manifest.hpp"

#include <fstream>
#include <sstream>

#include "crypto/hex.hpp"
#include "crypto/rsa.hpp"
#include "crypto/sha256.hpp"

namespace ota_agent {

namespace {
const uint8_t* bytes(const std::string& s) {
  return reinterpret_cast<const uint8_t*>(s.data());
}
}  // namespace

bool OtaManifest::verify(const std::string& pub_pem,
                         const std::string& image_path) const {
  const std::string actual = crypto::sha256_file_hex(image_path);
  if (actual.empty() || actual != image_sha256_hex) return false;
  return crypto::rsa_verify(pub_pem, bytes(image_sha256_hex),
                            image_sha256_hex.size(), signature.data(),
                            signature.size());
}

bool OtaManifest::create(const std::string& image_path,
                         const std::string& version,
                         const std::string& priv_pem, OtaManifest* out) {
  if (out == nullptr) return false;
  const std::string sha = crypto::sha256_file_hex(image_path);
  if (sha.empty()) return false;
  std::vector<uint8_t> sig;
  if (!crypto::rsa_sign(priv_pem, bytes(sha), sha.size(), &sig)) return false;
  out->version = version;
  out->image_sha256_hex = sha;
  out->signature = std::move(sig);
  return true;
}

bool OtaManifest::save(const std::string& path) const {
  std::ofstream f(path, std::ios::trunc);
  if (!f) return false;
  f << "version " << version << '\n';
  f << "sha256 " << image_sha256_hex << '\n';
  f << "signature " << crypto::to_hex(signature) << '\n';
  return static_cast<bool>(f);
}

bool OtaManifest::load(const std::string& path) {
  std::ifstream f(path);
  if (!f) return false;
  std::string line;
  while (std::getline(f, line)) {
    std::istringstream iss(line);
    std::string key;
    iss >> key;
    if (key == "version") {
      iss >> version;
    } else if (key == "sha256") {
      iss >> image_sha256_hex;
    } else if (key == "signature") {
      std::string hex;
      iss >> hex;
      if (!crypto::from_hex(hex, &signature)) return false;
    }
  }
  return true;
}

}  // namespace ota_agent
