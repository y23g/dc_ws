// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 文件分片器 (S09 / IF-25): 16MB 分片 + 分片/整文件 SHA256。
#ifndef UPLOADER__FILE_CHUNKER_HPP_
#define UPLOADER__FILE_CHUNKER_HPP_

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace uploader {

constexpr size_t kDefaultChunkSize = 16ull * 1024 * 1024;  // 16MB (IF-25)

class FileChunker {
 public:
  FileChunker(std::string path, size_t chunk_size = kDefaultChunkSize);

  /// 读取文件大小; 文件不存在返回 false。
  bool open();

  uint64_t file_size() const { return size_; }
  size_t chunk_size() const { return chunk_size_; }
  uint32_t total_chunks() const;

  /// 读取第 index 片到 out; 越界或读失败返回 false。
  bool read_chunk(uint32_t index, std::vector<uint8_t>* out) const;

  /// 整文件 SHA256 (hex); 流式计算。
  std::string file_sha256_hex() const;

 private:
  std::string path_;
  size_t chunk_size_;
  uint64_t size_ = 0;
  bool opened_ = false;
};

}  // namespace uploader

#endif  // UPLOADER__FILE_CHUNKER_HPP_
