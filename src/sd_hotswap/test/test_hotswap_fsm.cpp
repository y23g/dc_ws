// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include "sd_hotswap/hotswap_fsm.hpp"

using namespace sd_hotswap;

TEST(HotswapFsm, NormalLifecycle) {
  HotswapFsm fsm;
  EXPECT_EQ(fsm.state(), SdState::kAbsent);

  EXPECT_TRUE(fsm.on_event(SdEvent::kInserted).accepted);
  EXPECT_EQ(fsm.state(), SdState::kPresent);
  EXPECT_TRUE(fsm.on_event(SdEvent::kMounted).accepted);
  EXPECT_EQ(fsm.state(), SdState::kMounted);
  EXPECT_TRUE(fsm.on_event(SdEvent::kStartRecording).accepted);
  EXPECT_EQ(fsm.state(), SdState::kActive);
  EXPECT_TRUE(fsm.recording());
  EXPECT_TRUE(fsm.on_event(SdEvent::kStopRecording).accepted);
  EXPECT_EQ(fsm.state(), SdState::kMounted);
}

TEST(HotswapFsm, GracefulUnmount) {
  HotswapFsm fsm;
  fsm.on_event(SdEvent::kInserted);
  fsm.on_event(SdEvent::kMounted);
  EXPECT_TRUE(fsm.on_event(SdEvent::kUnmountRequest).accepted);
  EXPECT_EQ(fsm.state(), SdState::kUnmounting);
  EXPECT_TRUE(fsm.on_event(SdEvent::kUnmounted).accepted);
  EXPECT_EQ(fsm.state(), SdState::kPresent);
}

TEST(HotswapFsm, SurpriseEjectDuringRecording) {
  HotswapFsm fsm;
  fsm.on_event(SdEvent::kInserted);
  fsm.on_event(SdEvent::kMounted);
  fsm.on_event(SdEvent::kStartRecording);
  ASSERT_TRUE(fsm.recording());

  const auto r = fsm.on_event(SdEvent::kRemoved);
  EXPECT_TRUE(r.accepted);
  EXPECT_TRUE(r.surprise_eject);  // 关键: 录制中拔卡须可识别
  EXPECT_EQ(fsm.state(), SdState::kAbsent);
}

TEST(HotswapFsm, RemoveWhenIdleIsNotSurprise) {
  HotswapFsm fsm;
  fsm.on_event(SdEvent::kInserted);
  fsm.on_event(SdEvent::kMounted);
  const auto r = fsm.on_event(SdEvent::kRemoved);
  EXPECT_TRUE(r.accepted);
  EXPECT_FALSE(r.surprise_eject);
}

TEST(HotswapFsm, InvalidEventsRejected) {
  HotswapFsm fsm;  // ABSENT
  EXPECT_FALSE(fsm.on_event(SdEvent::kStartRecording).accepted);
  EXPECT_FALSE(fsm.on_event(SdEvent::kMounted).accepted);
  EXPECT_EQ(fsm.state(), SdState::kAbsent);
  // 已在 ABSENT 再拔卡: 无效。
  EXPECT_FALSE(fsm.on_event(SdEvent::kRemoved).accepted);
}

TEST(HotswapFsm, UnmountRequestDuringRecording) {
  HotswapFsm fsm;
  fsm.on_event(SdEvent::kInserted);
  fsm.on_event(SdEvent::kMounted);
  fsm.on_event(SdEvent::kStartRecording);
  EXPECT_TRUE(fsm.on_event(SdEvent::kUnmountRequest).accepted);
  EXPECT_EQ(fsm.state(), SdState::kUnmounting);
}
