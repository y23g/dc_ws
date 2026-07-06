// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "auth/zw101_fingerprint.hpp"

namespace auth {

std::string Zw101Fingerprint::capture() {
  if (!drv_) return "";
  if (drv_->getImage() != Zw101Driver::Status::OK) return "";
  if (drv_->genChar(1) != Zw101Driver::Status::OK) return "";
  return "1";  // CharBuffer1 标识
}

}  // namespace auth
