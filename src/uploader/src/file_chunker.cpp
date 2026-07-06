// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "uploader/file_chunker.hpp"

#include <sys/stat.h>

#include <fstream>
#include <utility>

#include "crypto/sha256.hpp"

namespace uploader {

FileChunker::FileChunker(std::string path, size_t chunk_size)
    : path_(std::move(path)), chunk_size_(chunk_size ? chunk_size : kDefaultChunkSize) {}

bool FileChunker::open() {
  struct stat st {};
  if (::stat(path_.c_str(), &st) != 0) return false;
  size_ = static_cast<uint64_t>(st.st_size);
  opened_ = true;
  return true;
}

uint32_t FileChunker::total_chunks() const {
  if (size_ == 0) return 0;
  return static_cast<uint32_t>((size_ + chunk_size_ - 1) / chunk_size_);
}

bool FileChunker::read_chunk(uint32_t index, std::vector<uint8_t>* out) const {
  if (!opened_ || out == nullptr || index >= total_chunks()) return false;
  const uint64_t offset = static_cast<uint64_t>(index) * chunk_size_;
  const size_t this_size =
      static_cast<size_t>(std::min<uint64_t>(chunk_size_, size_ - offset));

  std::ifstream f(path_, std::ios::binary);
  if (!f) return false;
  f.seekg(static_cast<std::streamoff>(offset));
  out->resize(this_size);
  f.read(reinterpret_cast<char*>(out->data()),
         static_cast<std::streamsize>(this_size));
  return f.gcount() == static_cast<std::streamsize>(this_size);
}

std::string FileChunker::file_sha256_hex() const {
  return crypto::sha256_file_hex(path_);
}

}  // namespace uploader
