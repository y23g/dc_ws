// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "ui/screen_model.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace ui {

namespace {

constexpr size_t kOledColumns = 21;
constexpr size_t kOledRows = 8;

std::string Clip(std::string s, size_t width = kOledColumns) {
  if (s.size() > width) s.resize(width);
  return s;
}

std::string Center(const std::string& text, size_t width = kOledColumns) {
  if (text.size() >= width) return Clip(text, width);
  const size_t left = (width - text.size()) / 2;
  return std::string(left, ' ') + text;
}

std::string Header(const ScreenState& s) {
  char buf[kOledColumns + 1];
  if (s.battery_pct > 100) {
    std::snprintf(buf, sizeof(buf), "BAT --%%  %2u/%2u",
                  s.devices_online, s.devices_total);
  } else {
    std::snprintf(buf, sizeof(buf), "BAT%3u%%  %2u/%2u",
                  s.battery_pct, s.devices_online, s.devices_total);
  }
  return Clip(buf);
}

std::string Timecode(uint32_t seconds) {
  const uint32_t h = seconds / 3600;
  const uint32_t m = (seconds / 60) % 60;
  const uint32_t s = seconds % 60;
  char buf[16];
  std::snprintf(buf, sizeof(buf), "%02u:%02u:%02u", h, m, s);
  return buf;
}

// 中文用 8x8 字符，每个汉字按 9 像素（8 + 1 间隔）计。
// 行宽：21 字符 = 126 像素（5x7） ≈ 14 汉字（8x8）。
constexpr size_t kCnColumns = 14;

}  // namespace

// ====================== setter ======================

void ScreenModel::set_screen_init() {
  if (state_.screen != ScreenId::INIT) {
    state_.screen = ScreenId::INIT;
    state_.self_test_progress = 0;
    touch();
  }
}

void ScreenModel::set_screen_finger_login() {
  if (state_.screen != ScreenId::FINGER_LOGIN) {
    state_.screen = ScreenId::FINGER_LOGIN;
    state_.operator_name = "-";   // 重置操作员，让下次 set_operator 能切屏
    touch();
  }
}

void ScreenModel::set_screen_recording() {
  if (state_.screen != ScreenId::RECORDING) {
    state_.screen = ScreenId::RECORDING;
    touch();
  }
}

void ScreenModel::set_screen_countdown(int seconds) {
  if (state_.screen != ScreenId::COUNTDOWN) {
    state_.screen = ScreenId::COUNTDOWN;
  }
  state_.countdown_seconds = seconds;
  touch();
}

void ScreenModel::set_countdown_seconds(int seconds) {
  if (state_.countdown_seconds != seconds) {
    state_.countdown_seconds = seconds;
    touch();
  }
}

void ScreenModel::set_session_state(const std::string& s) {
  // 把 ROS session_state 映射到内部 ScreenId
  ScreenId new_id = state_.screen;
  bool is_done = false;
  if (s == "IDLE" || s == "CALIBRATING") {
    new_id = ScreenId::FINGER_LOGIN;
  } else if (s == "INIT") {
    new_id = ScreenId::INIT;
  } else if (s == "READY") {
    new_id = ScreenId::READY;  // READY → LOGIN OK 屏
  } else if (s == "RECORDING") {
    new_id = ScreenId::RECORDING;
  } else if (s == "PAUSED") {
    new_id = ScreenId::PAUSED;
  } else if (s == "STOPPING" || s == "DONE") {
    new_id = ScreenId::STOPPING;
    is_done = true;
  } else if (s == "ERROR") {
    new_id = ScreenId::ERROR;
  }
  if (state_.screen != new_id) {
    state_.screen = new_id;
    // 切到 FINGER_LOGIN 时重置 operator_name，否则下次 set_operator 会跳过
    if (new_id == ScreenId::FINGER_LOGIN) {
      state_.operator_name = "-";
    }
    touch();
  }
  if (is_done) {
    show_transient("OK", 2000);
  }
}

void ScreenModel::set_operator(const std::string& name) {
  if (state_.operator_name != name) {
    state_.operator_name = name;
    // 操作员确定后切到 READY 屏，2 秒后弹层
    if (state_.screen == ScreenId::FINGER_LOGIN) {
      state_.screen = ScreenId::READY;
      show_transient("OK", 2000);
    }
    touch();
  }
}

void ScreenModel::set_battery(uint8_t pct) {
  pct = std::min<uint8_t>(pct, 100);
  if (state_.battery_pct != pct) {
    state_.battery_pct = pct;
    touch();
  }
}

void ScreenModel::set_storage(double free_gb) {
  if (state_.storage_free_gb != free_gb) {
    state_.storage_free_gb = free_gb;
    touch();
  }
}

void ScreenModel::set_devices(int online, int total) {
  online = std::max(0, online);
  total = std::max(0, total);
  if (state_.devices_online != online || state_.devices_total != total) {
    state_.devices_online = online;
    state_.devices_total = total;
    touch();
  }
}

void ScreenModel::set_self_test_progress(int pct) {
  pct = std::clamp(pct, 0, 100);
  if (state_.self_test_progress != pct) {
    state_.self_test_progress = pct;
    touch();
  }
}

void ScreenModel::set_recording_elapsed(uint32_t seconds) {
  if (state_.recording_elapsed_s != seconds) {
    state_.recording_elapsed_s = seconds;
    touch();
  }
}

void ScreenModel::set_alert(const std::string& message, bool device_lost) {
  if (!state_.alert_device_lost || state_.alert_message != message) {
    state_.alert_device_lost = device_lost;
    state_.alert_message = message;
    if (state_.screen != ScreenId::ERROR) {
      state_.screen = ScreenId::ERROR;
    }
    touch();
  }
}

void ScreenModel::clear_alert() {
  if (state_.alert_device_lost || !state_.alert_message.empty()) {
    state_.alert_device_lost = false;
    state_.alert_message.clear();
    if (state_.screen == ScreenId::ERROR) {
      state_.screen = ScreenId::FINGER_LOGIN;
    }
    touch();
  }
}

void ScreenModel::show_transient(const std::string& text, uint32_t /*duration_ms*/) {
  state_.transient_active = true;
  state_.transient_text = text;
  state_.transient_started_ms = 0;  // 由 ROS 时间戳校准（粗略）
  touch();
}

// ====================== render ======================

void ScreenModel::RenderInit(std::string lines[8]) const {
  // 屏 1：系统自检
  // 顶 1 行：标题
  // 中 1 行：百分数（3 位 ASCII）
  // 中 1 行：进度条（用 '-' 和 '#' 表示）
  // 底 1 行：状态文字
  lines[0] = "==SELF TEST==";
  lines[1] = Header(state_);
  lines[2] = "";
  char pct[8];
  std::snprintf(pct, sizeof(pct), "%3d%%", state_.self_test_progress);
  lines[3] = Center(pct);
  // 进度条：20 字符宽
  const int filled = state_.self_test_progress / 5;  // 0..20
  std::string bar = "[";
  for (int i = 0; i < 20; ++i) bar += i < filled ? '#' : '-';
  bar += "]";
  lines[4] = Center(bar);
  lines[5] = state_.self_test_progress >= 100 ? Center("DONE") : Center("CHECKING...");
  lines[6] = "";
  lines[7] = "";
}

void ScreenModel::RenderFingerLogin(std::string lines[8]) const {
  // 屏 2：指纹登录
  lines[0] = "==FINGER==";
  lines[1] = Header(state_);
  lines[2] = "";
  lines[3] = Center("PRESS");
  lines[4] = Center("FINGER");
  lines[5] = "";
  lines[6] = "";
  lines[7] = "";
}

void ScreenModel::RenderReady(std::string lines[8]) const {
  // 屏 3：登录成功，1 秒后切到倒计时
  lines[0] = "==LOGIN OK==";
  lines[1] = "";
  lines[2] = "";
  lines[3] = Center("OK!");
  lines[4] = Center(state_.transient_text.empty() ? "READY" : state_.transient_text);
  lines[5] = "";
  lines[6] = "";
  lines[7] = "";
}

void ScreenModel::RenderCountdown(std::string lines[8]) const {
  // 屏 4：倒计时 5/4/3/2/1
  lines[0] = "";
  lines[1] = "";
  lines[2] = "";
  // 中央大字（5x7 字符模拟大字）
  char big[8];
  std::snprintf(big, sizeof(big), "  %d  ", state_.countdown_seconds);
  lines[3] = big;
  lines[4] = "";
  lines[5] = "";
  lines[6] = Center("COUNTDOWN");
  lines[7] = "";
}

void ScreenModel::RenderRecording(std::string lines[8]) const {
  // 屏 4：采集中 — 与 ui_node.cpp OLED 布局一致
  lines[0] = "==RECORDING==";
  lines[1] = "   [采集中]";
  lines[2] = "";
  lines[3] = "";
  lines[4] = Center(Timecode(state_.recording_elapsed_s));
  char sto[24];
  std::snprintf(sto, sizeof(sto), "STO%4.1fGB",
                state_.storage_free_gb);
  lines[5] = Clip(sto);
  lines[6] = "K1 STOP";
  lines[7] = Header(state_);
}

void ScreenModel::RenderPaused(std::string lines[8]) const {
  // 屏 5：暂停 — 与 ui_node.cpp OLED 布局一致
  lines[0] = "==PAUSED==";
  lines[1] = "   [暂停]";
  lines[2] = "";
  lines[3] = "";
  lines[4] = Center(Timecode(state_.recording_elapsed_s));
  lines[5] = "";
  lines[6] = "K1 RESUME";
  lines[7] = Header(state_);
}

void ScreenModel::RenderStopping(std::string lines[8]) const {
  // 屏 6：停止/采集完成
  // 与 ui_node.cpp 的 OLED 绘制保持一致：
  //   page 0: 标题
  //   page 1-2: 中文"采集完成" 居中
  //   page 3: 空行
  //   page 4: 时长（居中）
  //   page 5: 存储占用
  //   page 6: K1 HOME 提示
  //   page 7: 状态条 (Header)
  lines[0] = "==DONE==";
  lines[1] = "   [采集完成]";   // 与 page 1-2 中文对应
  lines[2] = "";
  lines[3] = "";
  lines[4] = Center(Timecode(state_.recording_elapsed_s));
  char sto[24];
  std::snprintf(sto, sizeof(sto), "STO%4.1fGB",
                state_.storage_free_gb);
  lines[5] = Clip(sto);
  lines[6] = "K1 HOME";
  lines[7] = Header(state_);
}

void ScreenModel::RenderError(std::string lines[8]) const {
  // 屏 7：异常
  lines[0] = "==ERROR==";
  lines[1] = Header(state_);
  lines[2] = "";
  lines[3] = Center(state_.alert_device_lost ? "DEVICE LOST" : "ERR");
  lines[4] = Clip(state_.alert_message.empty() ? "Check devices" : state_.alert_message);
  lines[5] = "";
  lines[6] = Center("K1 RETRY");
  lines[7] = "";
}

void ScreenModel::render_oled_text(std::string lines[8]) const {
  for (size_t i = 0; i < 8; ++i) lines[i].clear();
  switch (state_.screen) {
    case ScreenId::INIT:       RenderInit(lines); break;
    case ScreenId::FINGER_LOGIN: RenderFingerLogin(lines); break;
    case ScreenId::READY:      RenderReady(lines); break;
    case ScreenId::COUNTDOWN:  RenderCountdown(lines); break;
    case ScreenId::RECORDING:  RenderRecording(lines); break;
    case ScreenId::PAUSED:     RenderPaused(lines); break;
    case ScreenId::STOPPING:   RenderStopping(lines); break;
    case ScreenId::ERROR:      RenderError(lines); break;
  }
}

std::vector<std::string> ScreenModel::render_oled_lines() const {
  std::string lines[8];
  render_oled_text(lines);
  return std::vector<std::string>(lines, lines + 8);
}

}  // namespace ui
