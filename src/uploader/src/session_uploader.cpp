// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "uploader/session_uploader.hpp"

#include <unordered_set>
#include <utility>
#include <vector>

#include "crypto/sha256.hpp"

namespace uploader {

using edge_agent_core::ChunkResult;
using edge_agent_core::Session;

SessionUploader::SessionUploader(
    std::shared_ptr<edge_agent_core::Transport> transport, int max_retries)
    : transport_(std::move(transport)), max_retries_(max_retries) {}

UploadStats SessionUploader::upload(const Session& session,
                                    const std::string& path,
                                    size_t chunk_size) {
  UploadStats stats;

  // Step2: 创建/确认云端会话 (IF-24)。
  const std::string sid = transport_->create_session(session);
  if (sid.empty()) {
    stats.error = "create_session 失败";
    return stats;
  }

  FileChunker chunker(path, chunk_size);
  if (!chunker.open()) {
    stats.error = "无法打开文件: " + path;
    return stats;
  }
  stats.total_chunks = chunker.total_chunks();

  // Step3a: 查询已收分片, 断点续传 (IF-26)。
  const auto received_vec = transport_->get_received_chunks(sid);
  const std::unordered_set<uint32_t> received(received_vec.begin(),
                                              received_vec.end());

  // Step3b: 逐片上传缺失分片 (IF-25), 带重试。
  std::vector<uint8_t> buf;
  for (uint32_t idx = 0; idx < stats.total_chunks; ++idx) {
    if (received.count(idx) > 0) {
      ++stats.skipped;
      continue;
    }
    if (!chunker.read_chunk(idx, &buf)) {
      stats.error = "读取分片失败: " + std::to_string(idx);
      return stats;
    }
    const std::string chunk_sha =
        crypto::sha256_hex(buf.data(), buf.size());

    bool sent = false;
    for (int attempt = 0; attempt <= max_retries_; ++attempt) {
      ++stats.attempts;
      const std::vector<std::byte> data(
          reinterpret_cast<const std::byte*>(buf.data()),
          reinterpret_cast<const std::byte*>(buf.data()) + buf.size());
      const ChunkResult r = transport_->upload_chunk(
          sid, idx, stats.total_chunks, chunk_sha, data);
      if (r.ok) {
        sent = true;
        break;
      }
    }
    if (!sent) {
      stats.error = "分片上传重试耗尽: " + std::to_string(idx);
      return stats;
    }
    ++stats.uploaded;
  }

  // Step4: 整文件 SHA256 完成确认 (IF-27)。
  stats.file_sha256 = chunker.file_sha256_hex();
  const auto summary = transport_->complete(sid, stats.file_sha256);
  stats.ok = !summary.session_id.empty();
  if (!stats.ok) stats.error = "complete 失败";
  return stats;
}

}  // namespace uploader
