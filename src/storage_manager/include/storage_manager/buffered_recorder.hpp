// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 缓冲录制器 (S05): 双缓冲队列 + 后台消费线程写 MCAP + 断点索引。
#ifndef STORAGE_MANAGER__BUFFERED_RECORDER_HPP_
#define STORAGE_MANAGER__BUFFERED_RECORDER_HPP_

#include <atomic>
#include <memory>
#include <string>
#include <thread>

#include "edge_agent_core/mcap_frame.hpp"
#include "edge_agent_core/mcap_writer.hpp"
#include "storage_manager/frame_queue.hpp"
#include "storage_manager/resume_index.hpp"

namespace storage_manager {

struct RecorderConfig {
  edge_agent_core::McapWriterConfig writer;
  size_t queue_capacity = 4096;
  OverflowPolicy policy = OverflowPolicy::kDropOldest;
  std::string resume_index_path;  ///< 空则不持久化索引
};

class BufferedRecorder {
 public:
  explicit BufferedRecorder(RecorderConfig config);
  ~BufferedRecorder();

  /// 登记 Topic Schema (start 前调用)。
  void add_schema(const std::string& topic,
                  const edge_agent_core::McapSchema& schema);

  /// 打开写入器, 启动后台消费线程。
  bool start();

  /// 生产者提交一帧 (非阻塞, 入队)。返回 false 表示被溢出策略丢弃。
  bool submit(edge_agent_core::McapFrame frame);

  /// 停止: 关闭队列, 排空, join, 关闭写入器, 更新索引。
  void stop();

  uint64_t frames_written() const;
  size_t frames_dropped() const { return queue_.dropped(); }
  size_t queue_high_water() const { return queue_.high_water(); }

 private:
  void consume_loop();

  RecorderConfig config_;
  std::vector<std::pair<std::string, edge_agent_core::McapSchema>> schemas_;
  BoundedFrameQueue<edge_agent_core::McapFrame> queue_;
  std::unique_ptr<edge_agent_core::McapBufferWriter> writer_;
  ResumeIndex index_;
  std::thread consumer_;
  std::atomic<bool> running_{false};
  uint64_t written_cached_ = 0;  ///< stop() 后保留, 供统计查询
};

}  // namespace storage_manager

#endif  // STORAGE_MANAGER__BUFFERED_RECORDER_HPP_
