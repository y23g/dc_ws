// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "session_manager/session_fsm.hpp"

namespace session_manager {

Result SessionFsm::on_event(Event event) {
  const State from = state_;

  // 错误事件: 任意非 ERROR 态 → ERROR。
  if (event == Event::kError) {
    if (state_ != State::kError) state_ = State::kError;
    return {state_ != from, state_};
  }

  switch (from) {
    case State::kIdle:
      if (event == Event::kInitialize) state_ = State::kInit;
      break;
    case State::kInit:
      if (event == Event::kCalibrateStart) state_ = State::kCalibrating;
      else if (event == Event::kReady) state_ = State::kReady;
      break;
    case State::kCalibrating:
      if (event == Event::kCalibrateDone) state_ = State::kReady;
      break;
    case State::kReady:
      if (event == Event::kStartRecord) state_ = State::kRecording;
      break;
    case State::kRecording:
      if (event == Event::kPause) state_ = State::kPaused;
      else if (event == Event::kStop) state_ = State::kStopping;
      break;
    case State::kPaused:
      if (event == Event::kResume) state_ = State::kRecording;
      else if (event == Event::kStop) state_ = State::kStopping;
      break;
    case State::kStopping:
      if (event == Event::kStopped) state_ = State::kIdle;
      break;
    case State::kError:
      if (event == Event::kReset) state_ = State::kIdle;
      break;
  }

  return {state_ != from, state_};
}

const char* SessionFsm::to_string(State state) {
  switch (state) {
    case State::kIdle: return "IDLE";
    case State::kInit: return "INIT";
    case State::kCalibrating: return "CALIBRATING";
    case State::kReady: return "READY";
    case State::kRecording: return "RECORDING";
    case State::kPaused: return "PAUSED";
    case State::kStopping: return "STOPPING";
    case State::kError: return "ERROR";
  }
  return "UNKNOWN";
}

}  // namespace session_manager
