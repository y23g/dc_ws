// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// SD 卡热插拔状态机 (S06): 录制中拔卡不崩, 安全切换 eMMC 溢出缓冲。
#ifndef SD_HOTSWAP__HOTSWAP_FSM_HPP_
#define SD_HOTSWAP__HOTSWAP_FSM_HPP_

namespace sd_hotswap {

enum class SdState {
  kAbsent,      ///< 无卡
  kPresent,     ///< 卡在位, 未挂载
  kMounted,     ///< 已挂载, 空闲
  kActive,      ///< 录制中
  kUnmounting,  ///< 卸载中
};

enum class SdEvent {
  kInserted,        ///< 插卡 (udev add)
  kMounted,         ///< 挂载成功
  kStartRecording,  ///< 开始录制
  kStopRecording,   ///< 停止录制
  kUnmountRequest,  ///< 请求卸载
  kUnmounted,       ///< 卸载完成
  kRemoved,         ///< 拔卡 (udev remove)
};

struct TransitionResult {
  bool accepted = false;        ///< 事件在当前状态是否合法
  bool surprise_eject = false;  ///< 录制中被拔卡 → 需切 eMMC + 告警
  SdState state = SdState::kAbsent;
};

/// 纯状态机; udev 事件由 HAL 注入 (见 block_device.hpp)。
class HotswapFsm {
 public:
  HotswapFsm() = default;

  TransitionResult on_event(SdEvent event);

  SdState state() const { return state_; }
  bool recording() const { return state_ == SdState::kActive; }

  static const char* to_string(SdState state);

 private:
  SdState state_ = SdState::kAbsent;
};

}  // namespace sd_hotswap

#endif  // SD_HOTSWAP__HOTSWAP_FSM_HPP_
