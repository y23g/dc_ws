// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "ota_agent/image_writer.hpp"

#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;

namespace ota_agent {

std::string FileImageWriter::slot_path(Slot slot) const {
  return (fs::path(base_dir_) / (std::string("slot_") + to_string(slot) + ".img"))
      .string();
}

bool FileImageWriter::write_slot(Slot slot, const std::string& image_path) {
  std::error_code ec;
  fs::create_directories(base_dir_, ec);
  if (ec) return false;
  fs::copy_file(image_path, slot_path(slot),
                fs::copy_options::overwrite_existing, ec);
  return !ec;
}

}  // namespace ota_agent
