// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 语义版本 (S10): 版本号管理与比较。
#ifndef OTA_AGENT__VERSION_HPP_
#define OTA_AGENT__VERSION_HPP_

#include <string>

namespace ota_agent {

struct Version {
  int major = 0;
  int minor = 0;
  int patch = 0;

  /// 解析 "x.y.z" (允许前缀 'v'); 失败返回 false。
  static bool parse(const std::string& s, Version* out);
  std::string str() const;

  bool operator==(const Version& o) const;
  bool operator<(const Version& o) const;
  bool is_newer_than(const Version& o) const { return o < *this; }
};

}  // namespace ota_agent

#endif  // OTA_AGENT__VERSION_HPP_
