// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include "edge_agent_msgs/msg/session_state.hpp"
#include "session_manager/session_fsm.hpp"

using namespace session_manager;

TEST(SessionFsm, HappyPathWithCalibration) {
  SessionFsm f;
  EXPECT_EQ(f.state(), State::kIdle);
  EXPECT_TRUE(f.on_event(Event::kInitialize).accepted);
  EXPECT_EQ(f.state(), State::kInit);
  EXPECT_TRUE(f.on_event(Event::kCalibrateStart).accepted);
  EXPECT_EQ(f.state(), State::kCalibrating);
  EXPECT_TRUE(f.on_event(Event::kCalibrateDone).accepted);
  EXPECT_EQ(f.state(), State::kReady);
  EXPECT_TRUE(f.on_event(Event::kStartRecord).accepted);
  EXPECT_EQ(f.state(), State::kRecording);
  EXPECT_TRUE(f.recording());
}

TEST(SessionFsm, SkipCalibration) {
  SessionFsm f;
  f.on_event(Event::kInitialize);
  EXPECT_TRUE(f.on_event(Event::kReady).accepted);  // INIT → READY
  EXPECT_EQ(f.state(), State::kReady);
}

TEST(SessionFsm, PauseResume) {
  SessionFsm f;
  f.on_event(Event::kInitialize);
  f.on_event(Event::kReady);
  f.on_event(Event::kStartRecord);
  EXPECT_TRUE(f.on_event(Event::kPause).accepted);
  EXPECT_EQ(f.state(), State::kPaused);
  EXPECT_TRUE(f.on_event(Event::kResume).accepted);
  EXPECT_EQ(f.state(), State::kRecording);
}

TEST(SessionFsm, StopFromRecordingAndPaused) {
  SessionFsm f;
  f.on_event(Event::kInitialize);
  f.on_event(Event::kReady);
  f.on_event(Event::kStartRecord);
  EXPECT_TRUE(f.on_event(Event::kStop).accepted);
  EXPECT_EQ(f.state(), State::kStopping);
  EXPECT_TRUE(f.on_event(Event::kStopped).accepted);
  EXPECT_EQ(f.state(), State::kIdle);

  SessionFsm g;
  g.on_event(Event::kInitialize);
  g.on_event(Event::kReady);
  g.on_event(Event::kStartRecord);
  g.on_event(Event::kPause);
  EXPECT_TRUE(g.on_event(Event::kStop).accepted);  // PAUSED → STOPPING
  EXPECT_EQ(g.state(), State::kStopping);
}

TEST(SessionFsm, ErrorFromAnyAndReset) {
  SessionFsm f;
  f.on_event(Event::kInitialize);
  f.on_event(Event::kReady);
  f.on_event(Event::kStartRecord);
  EXPECT_TRUE(f.on_event(Event::kError).accepted);
  EXPECT_EQ(f.state(), State::kError);
  EXPECT_FALSE(f.on_event(Event::kError).accepted);  // 已在 ERROR
  EXPECT_TRUE(f.on_event(Event::kReset).accepted);
  EXPECT_EQ(f.state(), State::kIdle);
}

TEST(SessionFsm, InvalidTransitionsRejected) {
  SessionFsm f;  // IDLE
  EXPECT_FALSE(f.on_event(Event::kStartRecord).accepted);
  EXPECT_FALSE(f.on_event(Event::kPause).accepted);
  EXPECT_FALSE(f.on_event(Event::kStopped).accepted);
  EXPECT_EQ(f.state(), State::kIdle);
}

TEST(SessionFsm, EnumMatchesMsgConstants) {
  using S = edge_agent_msgs::msg::SessionState;
  EXPECT_EQ(static_cast<uint8_t>(State::kIdle), S::STATE_IDLE);
  EXPECT_EQ(static_cast<uint8_t>(State::kRecording), S::STATE_RECORDING);
  EXPECT_EQ(static_cast<uint8_t>(State::kError), S::STATE_ERROR);
}
