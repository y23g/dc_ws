// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "storage_manager/resume_index.hpp"

#include <fstream>
#include <sstream>

namespace storage_manager {

void ResumeIndex::mark_writing(const std::string& path) {
  for (auto& e : entries_) {
    if (e.path == path) {
      e.status = FileStatus::kWriting;
      return;
    }
  }
  entries_.push_back({path, 0, FileStatus::kWriting});
}

void ResumeIndex::mark_complete(const std::string& path, uint64_t bytes) {
  for (auto& e : entries_) {
    if (e.path == path) {
      e.bytes = bytes;
      e.status = FileStatus::kComplete;
      return;
    }
  }
  entries_.push_back({path, bytes, FileStatus::kComplete});
}

std::optional<std::string> ResumeIndex::incomplete_file() const {
  for (auto it = entries_.rbegin(); it != entries_.rend(); ++it) {
    if (it->status == FileStatus::kWriting) return it->path;
  }
  return std::nullopt;
}

std::vector<std::string> ResumeIndex::complete_files() const {
  std::vector<std::string> out;
  for (const auto& e : entries_) {
    if (e.status == FileStatus::kComplete) out.push_back(e.path);
  }
  return out;
}

bool ResumeIndex::save(const std::string& path) const {
  std::ofstream f(path, std::ios::trunc);
  if (!f) return false;
  for (const auto& e : entries_) {
    f << e.path << ' ' << e.bytes << ' '
      << (e.status == FileStatus::kComplete ? "complete" : "writing") << '\n';
  }
  return static_cast<bool>(f);
}

bool ResumeIndex::load(const std::string& path) {
  std::ifstream f(path);
  if (!f) return false;
  entries_.clear();
  std::string line;
  while (std::getline(f, line)) {
    std::istringstream iss(line);
    FileEntry e;
    std::string status;
    if (!(iss >> e.path >> e.bytes >> status)) continue;
    e.status = (status == "complete") ? FileStatus::kComplete
                                      : FileStatus::kWriting;
    entries_.push_back(e);
  }
  return true;
}

}  // namespace storage_manager
