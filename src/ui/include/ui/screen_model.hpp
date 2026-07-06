// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#ifndef UI__SCREEN_MODEL_HPP_
#define UI__SCREEN_MODEL_HPP_

#include <cstdint>
#include <string>
#include <vector>

namespace ui {

// 7 个核心屏对应的状态机。
//  - INIT          : 系统启动自检
//  - FINGER_LOGIN  : 等待指纹登录
//  - READY         : 登录成功，1 秒后切到倒计时
//  - COUNTDOWN     : 采集前 5 秒倒计时
//  - RECORDING     : 采集中
//  - PAUSED        : 暂停
//  - STOPPING      : 停止/采集完成
//  - ERROR         : 异常
enum class ScreenId {
  INIT,
  FINGER_LOGIN,
  READY,
  COUNTDOWN,
  RECORDING,
  PAUSED,
  STOPPING,
  ERROR,
};

struct ScreenState {
  ScreenId screen = ScreenId::FINGER_LOGIN;
  std::string operator_name = "-";
  uint8_t battery_pct = 101;  // 101+ means not yet received, render as --%
  double storage_free_gb = 0.0;
  int devices_online = 0;
  int devices_total = 0;
  int self_test_progress = 0;        // 0..100
  uint32_t recording_elapsed_s = 0;
  int countdown_seconds = 5;        // 5/4/3/2/1
  bool alert_device_lost = false;
  std::string alert_message;
  bool transient_active = false;
  uint32_t transient_started_ms = 0;
  std::string transient_text;
};

class ScreenModel {
 public:
  // 屏幕切换 ----
  void set_screen_init();            // 切到系统自检屏 (INIT)
  void set_screen_finger_login();    // 切到指纹登录屏 (FINGER_LOGIN)
  void set_screen_recording();       // 切到采集中屏 (RECORDING)
  void set_screen_countdown(int seconds);  // 切到倒计时屏，seconds 5/4/3/2/1

  // ROS 主题订阅回调 ----
  void set_session_state(const std::string& s);
  void set_operator(const std::string& name);
  void set_battery(uint8_t pct);
  void set_storage(double free_gb);
  void set_devices(int online, int total);
  void set_self_test_progress(int pct);
  void set_recording_elapsed(uint32_t seconds);
  void set_countdown_seconds(int seconds);
  void set_alert(const std::string& message, bool device_lost);
  void clear_alert();

  // 短时弹层（"登录成功""采集完成"用）
  void show_transient(const std::string& text, uint32_t duration_ms);

  const ScreenState& state() const { return state_; }

  // 主渲染：返回 8 行文本（旧 API 兼容）和 5 个核心屏之一的标识
  void render_oled_text(std::string lines[8]) const;
  std::vector<std::string> render_oled_lines() const;  // 旧 API 兼容
  ScreenId current_screen() const { return state_.screen; }

  bool dirty() const { return dirty_; }
  void clear_dirty() { dirty_ = false; }
  void force_redraw() { touch(); }

 private:
  void touch() { dirty_ = true; }

  void RenderInit(std::string lines[8]) const;
  void RenderFingerLogin(std::string lines[8]) const;
  void RenderReady(std::string lines[8]) const;
  void RenderCountdown(std::string lines[8]) const;
  void RenderRecording(std::string lines[8]) const;
  void RenderPaused(std::string lines[8]) const;
  void RenderStopping(std::string lines[8]) const;
  void RenderError(std::string lines[8]) const;

  ScreenState state_;
  bool dirty_ = true;
};

}  // namespace ui

#endif  // UI__SCREEN_MODEL_HPP_
