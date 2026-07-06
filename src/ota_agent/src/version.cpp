// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "ota_agent/version.hpp"

#include <cstdio>
#include <sstream>

namespace ota_agent {

bool Version::parse(const std::string& s, Version* out) {
  if (out == nullptr || s.empty()) return false;
  std::string t = (s[0] == 'v' || s[0] == 'V') ? s.substr(1) : s;
  Version v;
  char dot1 = 0, dot2 = 0;
  std::istringstream iss(t);
  if (!(iss >> v.major)) return false;
  if (!(iss >> dot1) || dot1 != '.') return false;
  if (!(iss >> v.minor)) return false;
  if (!(iss >> dot2) || dot2 != '.') return false;
  if (!(iss >> v.patch)) return false;
  if (v.major < 0 || v.minor < 0 || v.patch < 0) return false;
  *out = v;
  return true;
}

std::string Version::str() const {
  char buf[48];
  std::snprintf(buf, sizeof(buf), "%d.%d.%d", major, minor, patch);
  return buf;
}

bool Version::operator==(const Version& o) const {
  return major == o.major && minor == o.minor && patch == o.patch;
}

bool Version::operator<(const Version& o) const {
  if (major != o.major) return major < o.major;
  if (minor != o.minor) return minor < o.minor;
  return patch < o.patch;
}

}  // namespace ota_agent
