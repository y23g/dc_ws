// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 会话控制状态机 (A01): 8 态 FSM, 值对齐 edge_agent_msgs/SessionState 常量。
#ifndef SESSION_MANAGER__SESSION_FSM_HPP_
#define SESSION_MANAGER__SESSION_FSM_HPP_

#include <cstdint>

namespace session_manager {

enum class State : uint8_t {
  kIdle = 0,
  kInit = 1,
  kCalibrating = 2,
  kReady = 3,
  kRecording = 4,
  kPaused = 5,
  kStopping = 6,
  kError = 7,
};

enum class Event {
  kInitialize,     ///< IDLE → INIT
  kCalibrateStart, ///< INIT → CALIBRATING
  kCalibrateDone,  ///< CALIBRATING → READY
  kReady,          ///< INIT → READY (跳过标定)
  kStartRecord,    ///< READY → RECORDING
  kPause,          ///< RECORDING → PAUSED
  kResume,         ///< PAUSED → RECORDING
  kStop,           ///< RECORDING/PAUSED → STOPPING
  kStopped,        ///< STOPPING → IDLE
  kError,          ///< 任意 → ERROR
  kReset,          ///< ERROR → IDLE
};

struct Result {
  bool accepted = false;
  State state = State::kIdle;
};

class SessionFsm {
 public:
  Result on_event(Event event);
  State state() const { return state_; }
  uint8_t to_msg() const { return static_cast<uint8_t>(state_); }
  bool recording() const { return state_ == State::kRecording; }

  static const char* to_string(State state);

 private:
  State state_ = State::kIdle;
};

}  // namespace session_manager

#endif  // SESSION_MANAGER__SESSION_FSM_HPP_
