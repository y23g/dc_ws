// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "storage_manager/buffered_recorder.hpp"

#include <utility>

namespace storage_manager {

BufferedRecorder::BufferedRecorder(RecorderConfig config)
    : config_(std::move(config)),
      queue_(config_.queue_capacity, config_.policy) {}

BufferedRecorder::~BufferedRecorder() { stop(); }

void BufferedRecorder::add_schema(const std::string& topic,
                                  const edge_agent_core::McapSchema& schema) {
  schemas_.emplace_back(topic, schema);
}

bool BufferedRecorder::start() {
  if (running_) return true;
  writer_ = std::make_unique<edge_agent_core::McapBufferWriter>(config_.writer);
  if (!writer_->open()) {
    writer_.reset();
    return false;
  }
  for (const auto& kv : schemas_) {
    writer_->register_schema(kv.first, kv.second);
  }
  running_ = true;
  consumer_ = std::thread([this] { consume_loop(); });
  return true;
}

bool BufferedRecorder::submit(edge_agent_core::McapFrame frame) {
  return queue_.push(std::move(frame));
}

void BufferedRecorder::consume_loop() {
  edge_agent_core::McapFrame frame;
  while (queue_.pop(&frame)) {
    writer_->write(frame);
  }
}

void BufferedRecorder::stop() {
  if (!running_) return;
  running_ = false;
  queue_.close();
  if (consumer_.joinable()) consumer_.join();
  if (writer_) {
    // 排空过程中文件正在写; 标记 writing → 完成。
    for (const auto& path : writer_->files()) index_.mark_writing(path);
    writer_->close();
    written_cached_ = writer_->frames_written();
    for (const auto& path : writer_->files()) {
      index_.mark_complete(path, writer_->bytes_written());
    }
    if (!config_.resume_index_path.empty()) {
      index_.save(config_.resume_index_path);
    }
    writer_.reset();
  }
}

uint64_t BufferedRecorder::frames_written() const {
  return writer_ ? writer_->frames_written() : written_cached_;
}

}  // namespace storage_manager
