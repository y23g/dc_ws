// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// OTA 升级清单 (S10): 镜像 SHA256 + RSA-2048 签名。
#ifndef OTA_AGENT__MANIFEST_HPP_
#define OTA_AGENT__MANIFEST_HPP_

#include <cstdint>
#include <string>
#include <vector>

namespace ota_agent {

struct OtaManifest {
  std::string version;
  std::string image_sha256_hex;       ///< 镜像内容摘要
  std::vector<uint8_t> signature;     ///< 私钥对 image_sha256_hex 的 RSA 签名

  /// 校验: 镜像实际 SHA256 == image_sha256_hex 且签名用 pub_pem 验证通过。
  bool verify(const std::string& pub_pem, const std::string& image_path) const;

  bool save(const std::string& path) const;
  bool load(const std::string& path);

  /// 构建签名清单 (打包端; bsdiff 差分可在此步对 image 预处理)。
  static bool create(const std::string& image_path, const std::string& version,
                     const std::string& priv_pem, OtaManifest* out);
};

}  // namespace ota_agent

#endif  // OTA_AGENT__MANIFEST_HPP_
