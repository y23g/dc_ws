// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "sd_hotswap/block_device.hpp"

#include <sys/stat.h>

namespace sd_hotswap {

bool PathBlockDevice::present() {
  struct stat st {};
  return ::stat(dev_path_.c_str(), &st) == 0;
}

}  // namespace sd_hotswap
