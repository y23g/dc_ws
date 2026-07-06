// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include <atomic>
#include <thread>
#include <vector>

#include "storage_manager/frame_queue.hpp"

using namespace storage_manager;

TEST(FrameQueue, PushPopOrder) {
  BoundedFrameQueue<int> q(10, OverflowPolicy::kReject);
  EXPECT_TRUE(q.push(1));
  EXPECT_TRUE(q.push(2));
  int v = 0;
  ASSERT_TRUE(q.pop(&v));
  EXPECT_EQ(v, 1);
  ASSERT_TRUE(q.pop(&v));
  EXPECT_EQ(v, 2);
}

TEST(FrameQueue, RejectPolicyDropsNew) {
  BoundedFrameQueue<int> q(2, OverflowPolicy::kReject);
  EXPECT_TRUE(q.push(1));
  EXPECT_TRUE(q.push(2));
  EXPECT_FALSE(q.push(3));  // 满, 拒绝
  EXPECT_EQ(q.dropped(), 1u);
  EXPECT_EQ(q.size(), 2u);
}

TEST(FrameQueue, DropOldestPolicyEvicts) {
  BoundedFrameQueue<int> q(2, OverflowPolicy::kDropOldest);
  q.push(1);
  q.push(2);
  q.push(3);  // 丢 1
  EXPECT_EQ(q.dropped(), 1u);
  int v = 0;
  q.pop(&v);
  EXPECT_EQ(v, 2);  // 1 已被丢
}

TEST(FrameQueue, CloseUnblocksConsumer) {
  BoundedFrameQueue<int> q(4, OverflowPolicy::kReject);
  std::atomic<bool> returned{false};
  std::thread t([&] {
    int v = 0;
    while (q.pop(&v)) { /* drain */ }
    returned = true;
  });
  q.close();
  t.join();
  EXPECT_TRUE(returned);
}

TEST(FrameQueue, ConcurrentProducerConsumer) {
  BoundedFrameQueue<int> q(64, OverflowPolicy::kReject);
  constexpr int kN = 10000;
  std::atomic<int> consumed{0};

  std::thread consumer([&] {
    int v = 0;
    while (q.pop(&v)) ++consumed;
  });

  int pushed = 0;
  for (int i = 0; i < kN; ++i) {
    while (!q.push(i)) std::this_thread::yield();  // 满则等待消费
    ++pushed;
  }
  q.close();
  consumer.join();

  EXPECT_EQ(pushed, kN);
  EXPECT_EQ(consumed.load(), kN);
  EXPECT_GT(q.high_water(), 0u);
}
