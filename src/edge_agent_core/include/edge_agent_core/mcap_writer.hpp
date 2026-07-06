// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// MCAP 本地缓冲写入器 (S02.2; 封包策略见 S02.1 协议文档 §2 / IF-39)。
// 封装 libmcap: LZ4 chunk、文件轮转、按 seq 跳变写 GAP 注释。
#ifndef EDGE_AGENT_CORE__MCAP_WRITER_HPP_
#define EDGE_AGENT_CORE__MCAP_WRITER_HPP_

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "edge_agent_core/mcap_frame.hpp"

namespace edge_agent_core {

struct McapWriterConfig {
  std::string directory;                          ///< MCAP 输出目录
  std::string file_prefix = "recording";          ///< 文件名前缀
  uint64_t chunk_size = 4ull * 1024 * 1024;        ///< 4MB (IF-39)
  uint64_t rotate_bytes = 2ull * 1024 * 1024 * 1024;  ///< 2GB 轮转
  uint64_t rotate_duration_ns = 30ull * 60 * 1000000000ull;  ///< 30min 轮转
  bool lz4 = true;                                 ///< LZ4 压缩
};

/// 单线程写入器 (生产者侧由 S05 双缓冲保证串行)。
class McapBufferWriter {
 public:
  explicit McapBufferWriter(McapWriterConfig config);
  ~McapBufferWriter();

  McapBufferWriter(const McapBufferWriter&) = delete;
  McapBufferWriter& operator=(const McapBufferWriter&) = delete;

  /// 打开首个文件 (目录不存在会创建)。
  bool open();

  /// 登记一个 Topic 的 Schema; 必须在 write 该 topic 前调用。
  bool register_schema(const std::string& topic, const McapSchema& schema);

  /// 写一帧; 自动处理轮转与 GAP 检测。返回 false 表示写失败。
  bool write(const McapFrame& frame);

  /// 关闭当前文件 (flush)。
  void close();

  uint64_t frames_written() const { return frames_written_; }
  uint64_t gaps_detected() const { return gaps_detected_; }
  uint64_t bytes_written() const { return bytes_written_; }
  uint32_t file_index() const { return file_index_; }
  const std::vector<std::string>& files() const { return files_; }

 private:
  struct TopicState {
    McapSchema schema;
    uint16_t schema_id = 0;
    uint16_t channel_id = 0;
    uint32_t last_seq = 0;
    bool has_last_seq = false;
    bool registered_in_file = false;
  };

  bool open_new_file();
  bool ensure_channel(TopicState& ts, const std::string& topic);
  void write_gap_annotation(const std::string& topic, GrtcTimestamp ts,
                            const std::string& reason);

  McapWriterConfig config_;
  struct Impl;                       // 隐藏 libmcap 细节
  std::unique_ptr<Impl> impl_;
  std::unordered_map<std::string, TopicState> topics_;

  uint32_t file_index_ = 0;
  uint64_t file_bytes_ = 0;
  GrtcTimestamp file_start_ts_ = 0;
  uint64_t frames_written_ = 0;
  uint64_t gaps_detected_ = 0;
  uint64_t bytes_written_ = 0;
  std::vector<std::string> files_;
  bool open_ = false;
};

}  // namespace edge_agent_core

#endif  // EDGE_AGENT_CORE__MCAP_WRITER_HPP_
