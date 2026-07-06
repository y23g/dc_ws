// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 断点续写索引 (S05.2): 记录 MCAP 文件分片状态, 崩溃后定位续写/续传点。
#ifndef STORAGE_MANAGER__RESUME_INDEX_HPP_
#define STORAGE_MANAGER__RESUME_INDEX_HPP_

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace storage_manager {

enum class FileStatus { kWriting, kComplete };

struct FileEntry {
  std::string path;
  uint64_t bytes = 0;
  FileStatus status = FileStatus::kWriting;
};

/// 文件级断点索引; 持久化为文本, 供录制器与上传器(S09)共用。
class ResumeIndex {
 public:
  /// 开始写一个新文件。
  void mark_writing(const std::string& path);
  /// 标记文件写完 (落盘后)。
  void mark_complete(const std::string& path, uint64_t bytes);

  const std::vector<FileEntry>& entries() const { return entries_; }
  /// 仍处于 writing 的最后一个文件 (崩溃残留, 需续写/校验)。
  std::optional<std::string> incomplete_file() const;
  /// 已完成且待上传的文件列表。
  std::vector<std::string> complete_files() const;

  bool save(const std::string& path) const;
  bool load(const std::string& path);

 private:
  std::vector<FileEntry> entries_;
};

}  // namespace storage_manager

#endif  // STORAGE_MANAGER__RESUME_INDEX_HPP_
