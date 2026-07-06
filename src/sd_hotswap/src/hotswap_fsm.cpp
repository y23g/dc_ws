// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "sd_hotswap/hotswap_fsm.hpp"

namespace sd_hotswap {

TransitionResult HotswapFsm::on_event(SdEvent event) {
  TransitionResult r;
  const SdState from = state_;

  // 拔卡在任意状态都受理; 录制中拔卡标记 surprise_eject。
  if (event == SdEvent::kRemoved) {
    r.accepted = (from != SdState::kAbsent);
    r.surprise_eject = (from == SdState::kActive);
    state_ = SdState::kAbsent;
    r.state = state_;
    return r;
  }

  switch (from) {
    case SdState::kAbsent:
      if (event == SdEvent::kInserted) state_ = SdState::kPresent;
      break;
    case SdState::kPresent:
      if (event == SdEvent::kMounted) state_ = SdState::kMounted;
      break;
    case SdState::kMounted:
      if (event == SdEvent::kStartRecording) state_ = SdState::kActive;
      else if (event == SdEvent::kUnmountRequest) state_ = SdState::kUnmounting;
      break;
    case SdState::kActive:
      if (event == SdEvent::kStopRecording) state_ = SdState::kMounted;
      else if (event == SdEvent::kUnmountRequest) state_ = SdState::kUnmounting;
      break;
    case SdState::kUnmounting:
      if (event == SdEvent::kUnmounted) state_ = SdState::kPresent;
      break;
  }

  r.accepted = (state_ != from);
  r.state = state_;
  return r;
}

const char* HotswapFsm::to_string(SdState state) {
  switch (state) {
    case SdState::kAbsent: return "ABSENT";
    case SdState::kPresent: return "PRESENT";
    case SdState::kMounted: return "MOUNTED";
    case SdState::kActive: return "ACTIVE";
    case SdState::kUnmounting: return "UNMOUNTING";
  }
  return "UNKNOWN";
}

}  // namespace sd_hotswap
