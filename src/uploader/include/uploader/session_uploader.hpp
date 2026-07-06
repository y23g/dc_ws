// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 会话上传器 (S09): 4 步 gRPC 上传编排 + 断点续传 + 重试。
#ifndef UPLOADER__SESSION_UPLOADER_HPP_
#define UPLOADER__SESSION_UPLOADER_HPP_

#include <cstddef>
#include <memory>
#include <string>

#include "edge_agent_core/transport.hpp"
#include "edge_agent_core/types.hpp"
#include "uploader/file_chunker.hpp"

namespace uploader {

struct UploadStats {
  bool ok = false;
  uint32_t total_chunks = 0;
  uint32_t uploaded = 0;   ///< 实际上传的分片数
  uint32_t skipped = 0;    ///< 断点续传跳过 (已在云端) 的分片数
  uint32_t attempts = 0;   ///< 总尝试次数 (含重试)
  std::string file_sha256;
  std::string error;
};

/// 编排 IF-24 建会话 → IF-26 查已收 → IF-25 传缺失 → IF-27 完成。
class SessionUploader {
 public:
  explicit SessionUploader(
      std::shared_ptr<edge_agent_core::Transport> transport,
      int max_retries = 3);

  UploadStats upload(const edge_agent_core::Session& session,
                     const std::string& path,
                     size_t chunk_size = kDefaultChunkSize);

 private:
  std::shared_ptr<edge_agent_core::Transport> transport_;
  int max_retries_;
};

}  // namespace uploader

#endif  // UPLOADER__SESSION_UPLOADER_HPP_
