// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "edge_agent_core/mcap_writer.hpp"

#include <cstdio>
#include <filesystem>
#include <system_error>
#include <utility>

#define MCAP_COMPRESSION_NO_ZSTD  // 仅 LZ4
#include "mcap/writer.hpp"

namespace fs = std::filesystem;

namespace edge_agent_core {

struct McapBufferWriter::Impl {
  mcap::McapWriter writer;
};

McapBufferWriter::McapBufferWriter(McapWriterConfig config)
    : config_(std::move(config)), impl_(std::make_unique<Impl>()) {}

McapBufferWriter::~McapBufferWriter() { close(); }

namespace {
std::string make_path(const McapWriterConfig& c, uint32_t idx) {
  char name[80];
  std::snprintf(name, sizeof(name), "%s_%03u.mcap", c.file_prefix.c_str(), idx);
  return (fs::path(c.directory) / name).string();
}
}  // namespace

bool McapBufferWriter::open() {
  if (open_) return true;
  std::error_code ec;
  fs::create_directories(config_.directory, ec);
  if (ec) return false;
  return open_new_file();
}

bool McapBufferWriter::open_new_file() {
  if (open_) {
    impl_->writer.close();
    open_ = false;
  }
  ++file_index_;  // 从 001 起
  const std::string path = make_path(config_, file_index_);

  mcap::McapWriterOptions opts("ros2");
  opts.compression =
      config_.lz4 ? mcap::Compression::Lz4 : mcap::Compression::None;
  opts.chunkSize = config_.chunk_size;

  const auto status = impl_->writer.open(path, opts);
  if (!status.ok()) return false;

  files_.push_back(path);
  file_bytes_ = 0;
  file_start_ts_ = 0;
  // schema/channel 是按文件登记的, 轮转后需重新登记。
  for (auto& kv : topics_) kv.second.registered_in_file = false;
  open_ = true;
  return true;
}

bool McapBufferWriter::register_schema(const std::string& topic,
                                       const McapSchema& schema) {
  auto& ts = topics_[topic];
  ts.schema = schema;
  ts.registered_in_file = false;
  return true;
}

bool McapBufferWriter::ensure_channel(TopicState& ts, const std::string& topic) {
  if (ts.registered_in_file) return true;
  mcap::Schema schema(ts.schema.name, ts.schema.encoding, ts.schema.data);
  impl_->writer.addSchema(schema);
  ts.schema_id = schema.id;
  mcap::Channel channel(topic, "cdr", schema.id);
  impl_->writer.addChannel(channel);
  ts.channel_id = channel.id;
  ts.registered_in_file = true;
  return true;
}

void McapBufferWriter::write_gap_annotation(const std::string& topic,
                                            GrtcTimestamp ts,
                                            const std::string& reason) {
  mcap::Metadata md;
  md.name = "gap";
  md.metadata["topic"] = topic;
  md.metadata["ts"] = std::to_string(ts);
  md.metadata["reason"] = reason;
  (void)impl_->writer.write(md);  // GAP 注释尽力而为, 失败不影响主数据流
}

bool McapBufferWriter::write(const McapFrame& frame) {
  if (!open_) return false;
  auto it = topics_.find(frame.topic);
  if (it == topics_.end()) return false;  // 未登记 Schema, 拒写
  TopicState& ts = it->second;

  // 轮转判定: 字节数或时长 (IF-39: 2GB / 30min)。
  bool rotate = file_bytes_ >= config_.rotate_bytes;
  if (!rotate && file_start_ts_ != 0 && frame.grtc_ts_ns > file_start_ts_) {
    rotate = (frame.grtc_ts_ns - file_start_ts_) >= config_.rotate_duration_ns;
  }
  if (rotate && !open_new_file()) return false;

  if (!ensure_channel(ts, frame.topic)) return false;

  // GAP 检测: seq 跳变 (IF-40)。
  if (ts.has_last_seq && frame.seq != ts.last_seq + 1) {
    write_gap_annotation(frame.topic, frame.grtc_ts_ns, "seq_gap");
    ++gaps_detected_;
  }
  ts.last_seq = frame.seq;
  ts.has_last_seq = true;

  mcap::Message msg;
  msg.channelId = ts.channel_id;
  msg.sequence = frame.seq;
  msg.logTime = frame.grtc_ts_ns;
  msg.publishTime = frame.grtc_ts_ns;
  msg.data = frame.payload.data();
  msg.dataSize = frame.payload.size();

  const auto status = impl_->writer.write(msg);
  if (!status.ok()) return false;

  if (file_start_ts_ == 0) file_start_ts_ = frame.grtc_ts_ns;
  const uint64_t n = frame.payload.size();
  file_bytes_ += n;
  bytes_written_ += n;
  ++frames_written_;
  return true;
}

void McapBufferWriter::close() {
  if (open_) {
    impl_->writer.close();
    open_ = false;
  }
}

}  // namespace edge_agent_core
