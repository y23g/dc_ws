// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 双缓冲帧队列 (S05.1): 生产者(采集)↔消费者(磁盘写入) 线程安全有界队列。
#ifndef STORAGE_MANAGER__FRAME_QUEUE_HPP_
#define STORAGE_MANAGER__FRAME_QUEUE_HPP_

#include <condition_variable>
#include <cstddef>
#include <deque>
#include <mutex>
#include <utility>

namespace storage_manager {

/// 队列满时的策略。
enum class OverflowPolicy {
  kDropOldest,  ///< 丢最旧帧 (录制场景: 保最新)
  kReject,      ///< 拒绝新帧 (返回 false)
};

template <typename T>
class BoundedFrameQueue {
 public:
  BoundedFrameQueue(size_t capacity, OverflowPolicy policy)
      : capacity_(capacity), policy_(policy) {}

  /// 入队; 满且 Reject 时返回 false。
  bool push(T item) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (q_.size() >= capacity_) {
      if (policy_ == OverflowPolicy::kReject) {
        ++dropped_;
        return false;
      }
      q_.pop_front();  // kDropOldest
      ++dropped_;
    }
    q_.push_back(std::move(item));
    if (q_.size() > high_water_) high_water_ = q_.size();
    cv_.notify_one();
    return true;
  }

  /// 出队; 阻塞至有数据或队列关闭。关闭且空返回 false。
  bool pop(T* out) {
    std::unique_lock<std::mutex> lock(mutex_);
    cv_.wait(lock, [this] { return !q_.empty() || closed_; });
    if (q_.empty()) return false;
    *out = std::move(q_.front());
    q_.pop_front();
    return true;
  }

  /// 关闭队列, 唤醒所有等待的消费者。
  void close() {
    {
      std::lock_guard<std::mutex> lock(mutex_);
      closed_ = true;
    }
    cv_.notify_all();
  }

  size_t size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return q_.size();
  }
  size_t dropped() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return dropped_;
  }
  size_t high_water() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return high_water_;
  }

 private:
  mutable std::mutex mutex_;
  std::condition_variable cv_;
  std::deque<T> q_;
  size_t capacity_;
  OverflowPolicy policy_;
  size_t dropped_ = 0;
  size_t high_water_ = 0;
  bool closed_ = false;
};

}  // namespace storage_manager

#endif  // STORAGE_MANAGER__FRAME_QUEUE_HPP_
