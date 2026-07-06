// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "ota_agent/ota_updater.hpp"

#include <utility>

namespace ota_agent {

OtaUpdater::OtaUpdater(std::string pub_pem, SlotManager* slots,
                       ImageWriter* writer)
    : pub_pem_(std::move(pub_pem)), slots_(slots), writer_(writer) {}

ApplyResult OtaUpdater::apply(const OtaManifest& manifest,
                              const std::string& image_path) {
  ApplyResult r;
  r.target = slots_->inactive();

  if (!manifest.verify(pub_pem_, image_path)) {
    r.error = "签名/摘要校验失败";
    return r;
  }
  if (!writer_->write_slot(r.target, image_path)) {
    r.error = "写入槽失败";
    return r;
  }
  slots_->begin_update();
  r.ok = true;
  return r;
}

}  // namespace ota_agent
