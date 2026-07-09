// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <array>
#include <chrono>
#include <cstdio>
#include <memory>
#include <set>
#include <sstream>
#include <string>

#include "diagnostic_msgs/msg/diagnostic_array.hpp"
#include "diagnostic_msgs/msg/diagnostic_status.hpp"
#include "rclcpp/rclcpp.hpp"

#include "edge_agent_msgs/msg/clock_sync.hpp"
#include "edge_agent_msgs/msg/device_status.hpp"
#include "edge_agent_msgs/msg/session_state.hpp"
#include "edge_agent_msgs/msg/system_alert.hpp"
#include "ui/oled_display.hpp"
#include "ui/screen_model.hpp"

#include "edge_agent_msgs/msg/button_event.hpp"
#include "rosbag2_interfaces/srv/pause.hpp"
#include "rosbag2_interfaces/srv/resume.hpp"
#include "rosbag2_interfaces/srv/stop.hpp"
#include "std_msgs/msg/string.hpp"
#include "edge_agent_msgs/msg/system_alert.hpp"
#include "std_msgs/msg/bool.hpp"

using ScreenId = ui::ScreenId;

namespace ui {

class UiNode : public rclcpp::Node {
 public:
  UiNode() : rclcpp::Node("ui") {
    const bool oled_enabled = declare_parameter<bool>("oled_enabled", true);
    const std::string oled_device =
        declare_parameter<std::string>("oled_device", "/dev/i2c-2");
    const int oled_address = declare_parameter<int>("oled_address", 0x3c);
    const int oled_column_offset = declare_parameter<int>("oled_column_offset", 2);

    if (oled_enabled) {
      oled_ = std::make_unique<OledDisplay>(
          oled_device, static_cast<uint8_t>(oled_address), oled_column_offset);
      if (!oled_->open()) {
        RCLCPP_WARN(get_logger(), "OLED disabled: %s", oled_->last_error().c_str());
        oled_.reset();
      } else {
        RCLCPP_INFO(get_logger(), "OLED opened on %s addr=0x%02x",
                    oled_device.c_str(), oled_address);
      }
    }

    // 启动时进入 HOME 待机屏；K1 长按启动完整采集流程后再进入 INIT。
    model_.set_screen_home();
    init_first_render_done_ = false;
    init_max_items_ = 0;

    // 系统告警发布（保留 K1 长按 3s 关机用）
    alert_pub_ = create_publisher<edge_agent_msgs::msg::SystemAlert>(
        "/system_alert", 10);

    // 会话状态发布（K3 短按 暂停/恢复用）
    session_state_pub_ = create_publisher<edge_agent_msgs::msg::SessionState>(
        "/session/state", 10);
    bag_pause_client_ =
        create_client<rosbag2_interfaces::srv::Pause>("/zing1_bag_recorder/pause");
    bag_resume_client_ =
        create_client<rosbag2_interfaces::srv::Resume>("/zing1_bag_recorder/resume");
    bag_stop_client_ =
        create_client<rosbag2_interfaces::srv::Stop>("/zing1_bag_recorder/stop");

    // 按键事件订阅（button_input_node 发布）
    // 物理 K1=IO14 控屏，物理 K2=IO13 控制采集开始/暂停。
    button_sub_ = create_subscription<edge_agent_msgs::msg::ButtonEvent>(
        "/button_event", 10,
        [this](const edge_agent_msgs::msg::ButtonEvent& be) {
          if (be.button_id != 1 && be.button_id != 2 &&
              be.button_id != 3 && be.button_id != 4) return;
          if (be.event_type == 1) {       // EVENT_LONG_PRESS
            if (be.button_id == 1) {
              handle_k1_long_press();     // K1 长按由 flow_control_node 启停完整流程
            } else if (be.button_id == 2) {
              handle_k2_long_press();     // K2 长按 → 结束采集
            }
          } else if (be.event_type == 0) { // EVENT_SHORT_PRESS
            if (be.button_id == 1 || be.button_id == 4) {
              handle_k4_short_press();    // K1/兼容K4 短按 → 开关屏
            } else if (be.button_id == 2) {
              handle_k2_short_press();    // K2 短按 → 开始/暂停/继续采集
            } else if (be.button_id == 3) {
              handle_k3_short_press();    // K3 短按 → 暂停/恢复采集
            }
          }
        });

    flow_state_sub_ = create_subscription<std_msgs::msg::String>(
        "/flow/state", rclcpp::QoS(1).transient_local().reliable(),
        [this](const std_msgs::msg::String& m) {
          handle_flow_state(m.data);
        });
    cloud_upload_state_sub_ = create_subscription<std_msgs::msg::String>(
        "/cloud/upload_state", rclcpp::QoS(1).transient_local().reliable(),
        [this](const std_msgs::msg::String& m) {
          if (m.data == "UPLOADING") {
            model_.show_transient("UPLOADING", 1500);
          } else if (m.data == "UPLOADED") {
            model_.show_transient("UPLOAD OK", 2000);
          } else if (m.data == "UPLOAD_FAILED") {
            model_.show_transient("UPLOAD FAIL", 2500);
          }
        });

    // 指纹识别结果订阅（验证成功 → 切 READY，随后进入采集页等待 K2）
    finger_sub_ = create_subscription<std_msgs::msg::Bool>(
        "/fingerprint/result", 10,
        [this](const std_msgs::msg::Bool& m) {
          RCLCPP_INFO(get_logger(), "FP callback: data=%s screen=%d",
                      m.data ? "true" : "false", (int)model_.current_screen());
          if (m.data) {
            if (model_.current_screen() != ScreenId::FINGER_LOGIN) {
              return;  // 不在指纹验证屏
            }
            model_.set_operator(fp_operator_);  // FINGER_LOGIN → READY (来自 /fingerprint/operator_id)
            RCLCPP_INFO(get_logger(), "指纹登录成功 -> 等待 K2 开始采集");
          } else {
            if (model_.current_screen() == ScreenId::FINGER_LOGIN) {
              model_.show_transient("验证失败", 1500);
            }
          }
        });

    // 操作员 ID 订阅（指纹验证节点在 result=true 前发布）
    fp_operator_sub_ = create_subscription<std_msgs::msg::String>(
        "/fingerprint/operator_id", 10,
        [this](const std_msgs::msg::String& m) {
          fp_operator_ = m.data;
          RCLCPP_INFO(get_logger(), "FP operator_id set to: %s", fp_operator_.c_str());
        });

    session_sub_ = create_subscription<edge_agent_msgs::msg::SessionState>(
        "/session/state", 10, [this](const edge_agent_msgs::msg::SessionState& m) {
          const std::string state = state_name(m.state);
          RCLCPP_INFO(get_logger(), "SS callback: state=%s op=%s screen=%d pending=%d rec_started=%d",
                      state.c_str(), m.operator_id.c_str(), (int)model_.current_screen(),
                      (int)pending_recording_, (int)recording_started_);
          // READY 屏 2 秒停留期间不接受下游采集状态，避免绕过 K2 自动开录。
          if (model_.current_screen() == ScreenId::READY &&
              state != "READY" && state != "IDLE" && state != "ERROR") {
            RCLCPP_INFO(get_logger(), "READY holds until K2; ignore state=%s",
                        state.c_str());
            return;  // 屏仍在 READY → 忽略下游消息
          }
          model_.set_session_state(state);
          if (!m.operator_id.empty()) model_.set_operator(m.operator_id);

          if (state == "RECORDING" && !recording_started_) {
            // 恢复 RECORDING：保持 paused_elapsed_s_ 不变，只重置起始时间
            recording_started_ = true;
            recording_start_ = now();
          } else if (state == "READY" || state == "IDLE") {
            recording_started_ = false;
            paused_elapsed_s_ = 0;
            model_.set_recording_elapsed(0);
            if (state == "READY") model_.clear_alert();
          } else if (state == "PAUSED" && recording_started_) {
            paused_elapsed_s_ = elapsed_recording_seconds();
            recording_started_ = false;
          }
        });

    status_sub_ = create_subscription<edge_agent_msgs::msg::DeviceStatus>(
        "/device/status", 10, [this](const edge_agent_msgs::msg::DeviceStatus& m) {
          model_.set_battery(m.battery_pct);
          model_.set_storage(m.storage_free_gb);
          if (!m.device_id.empty()) {
            online_devices_.insert(m.device_id);
            model_.set_devices(static_cast<int>(online_devices_.size()), 3);
          }
        });

    clock_sub_ = create_subscription<edge_agent_msgs::msg::ClockSync>(
        "/clock/sync", 10, [this](const edge_agent_msgs::msg::ClockSync& m) {
          // set_clock 已废弃（屏不再显示时钟），保留订阅以免 ROS 图警告
          (void)m;
        });

    diagnostics_sub_ = create_subscription<diagnostic_msgs::msg::DiagnosticArray>(
        "/diagnostics", 10, [this](const diagnostic_msgs::msg::DiagnosticArray& m) {
          RCLCPP_INFO(get_logger(), "diagnostics 回调: items=%zu", m.status.size());
          // 用 self_test_node 的实际报告算进度：items 数 / 期望总项数
          // 期望总项数由 self_test_node 配置决定 (5 项)
          constexpr int kExpectedItems = 5;
          int pct = (m.status.size() >= static_cast<size_t>(kExpectedItems))
                        ? 100
                        : (m.status.size() * 100 / kExpectedItems);

          // 只有还停在 INIT 屏时才更新自检进度，避免后续诊断打断其他屏
          if (model_.current_screen() == ScreenId::INIT) {
            const int prev_pct = model_.state().self_test_progress;
            // 接受任何新最大 item 数。
            // self_test_node 是累积发布（1→2→3→4→5），所以新发布的 size
            // 一定 > 上一次记录的 init_max_items_。如果错过中间的累积
            // （例如 UI 比 self_test 晚启动），直接跳到当前累积值即可。
            if (m.status.size() > init_max_items_) {
              init_max_items_ = m.status.size();
              model_.set_self_test_progress(pct);
              if (pct != prev_pct) {
                init_partial_dirty_ = true;
              }
            }
          }

          for (const auto& status : m.status) {
            if (status.level >= diagnostic_msgs::msg::DiagnosticStatus::ERROR) {
              model_.set_alert(status.name + " failed", false);
              break;
            }
          }
          // 自检全部跑完 (5/5) → 切到指纹登录屏
          // 使用 init_max_items_ 确保是逐步收到的 5 项，不是旧消息
          if (init_max_items_ >= static_cast<size_t>(kExpectedItems) &&
              model_.current_screen() == ScreenId::INIT) {
            init_first_render_done_ = false;
            init_max_items_ = 0;
            model_.set_screen_finger_login();
          }
        });

    alert_sub_ = create_subscription<edge_agent_msgs::msg::SystemAlert>(
        "/system_alert", 10, [this](const edge_agent_msgs::msg::SystemAlert& m) {
          model_.set_alert(alert_text(m), is_device_lost(m.reason));
        });

    timer_ = create_wall_timer(std::chrono::milliseconds(100), [this] { refresh(); });
    RCLCPP_INFO(get_logger(), "ui started (OLED + log fallback)");
  }

 private:
  static std::string state_name(uint8_t s) {
    static const std::array<const char*, 8> names = {
        "IDLE",      "INIT",   "CALIBRATING", "READY",
        "RECORDING", "PAUSED", "STOPPING",    "ERROR"};
    return s < names.size() ? names[s] : "UNKNOWN";
  }

  static bool is_device_lost(uint8_t reason) {
    using Alert = edge_agent_msgs::msg::SystemAlert;
    return reason == Alert::REASON_HEARTBEAT_TIMEOUT ||
           reason == Alert::REASON_USB_DISCONNECT ||
           reason == Alert::REASON_DEVICE_DISCONNECT;
  }

  static std::string reason_name(uint8_t reason) {
    using Alert = edge_agent_msgs::msg::SystemAlert;
    switch (reason) {
      case Alert::REASON_HEARTBEAT_TIMEOUT: return "heartbeat timeout";
      case Alert::REASON_USB_DISCONNECT: return "usb disconnect";
      case Alert::REASON_BATTERY_SWAP: return "battery swap";
      case Alert::REASON_BATTERY_LOW: return "battery low";
      case Alert::REASON_SENSOR_FAIL: return "sensor fail";
      case Alert::REASON_STORAGE_FULL: return "storage full";
      case Alert::REASON_CLOCK_DRIFT: return "clock drift";
      case Alert::REASON_SD_EJECT: return "sd eject";
      case Alert::REASON_DEVICE_DISCONNECT: return "device disconnect";
      case Alert::REASON_SELFTEST_FAIL: return "selftest fail";
      default: return "system alert";
    }
  }

  static std::string alert_text(const edge_agent_msgs::msg::SystemAlert& m) {
    if (!m.device_id.empty()) {
      return m.device_id + " " + reason_name(m.reason);
    }
    return reason_name(m.reason);
  }

  uint32_t elapsed_recording_seconds() {
    if (!recording_started_) return paused_elapsed_s_;
    const auto elapsed = now() - recording_start_;
    return paused_elapsed_s_ + static_cast<uint32_t>(elapsed.seconds());
  }

  void handle_flow_state(const std::string& state) {
    RCLCPP_INFO(get_logger(), "flow_state=%s screen=%d",
                state.c_str(), (int)model_.current_screen());
    if (state == "HOME") {
      flow_active_ = false;
      recording_started_ = false;
      paused_elapsed_s_ = 0;
      pending_recording_ = false;
      ready_started_ns_ = 0;
      init_timeout_ns_ = 0;
      init_max_items_ = 0;
      init_first_render_done_ = false;
      last_rendered_recording_s_ = UINT32_MAX;
      model_.set_screen_home();
    } else if (state == "STARTING" || state == "RUNNING") {
      flow_active_ = true;
      if (model_.current_screen() == ScreenId::HOME) {
        model_.set_screen_init();
      }
    } else if (state == "DONE") {
      flow_active_ = true;
      model_.set_session_state("DONE");
    } else if (state == "CLEANING") {
      flow_active_ = true;
      model_.show_transient("CLEANING", 1500);
    }
  }

  void refresh() {
    // 录制计时：只有 K2 触发 RECORDING 后才更新。
    if (model_.current_screen() == ScreenId::RECORDING && recording_started_) {
      const uint32_t s = elapsed_recording_seconds();
      if (s != last_rendered_recording_s_) {
        last_rendered_recording_s_ = s;
        model_.set_recording_elapsed(s);
      }
    }

    // READY 屏停留 2 秒后进入采集页，但计时保持 00:00，等待 K2 开始。
    if (model_.current_screen() == ScreenId::READY) {
      if (ready_started_ns_ == 0) {
        ready_started_ns_ = now().nanoseconds();
      } else if (now().nanoseconds() - ready_started_ns_ >= 2000000000LL) {
        ready_started_ns_ = 0;
        pending_recording_ = false;
        recording_started_ = false;
        paused_elapsed_s_ = 0;
        last_rendered_recording_s_ = UINT32_MAX;
        model_.set_recording_elapsed(0);
        model_.set_screen_recording();
      }
    } else {
      ready_started_ns_ = 0;
    }

    // INIT 屏超时兜底：10 秒没有收到 diagnostics → 自动跳到 FINGER_LOGIN
    if (model_.current_screen() == ScreenId::INIT && init_first_render_done_) {
      if (init_timeout_ns_ == 0) {
        init_timeout_ns_ = now().nanoseconds();
      } else if (now().nanoseconds() - init_timeout_ns_ >= 20000000000LL) {  // 20s 超时
        RCLCPP_WARN(get_logger(), "自检超时 10s，跳过 INIT");
        init_timeout_ns_ = 0;
        model_.set_screen_finger_login();
      }
    } else {
      init_timeout_ns_ = 0;
    }

    if (!model_.dirty()) return;
    if (!oled_ || !oled_->is_open()) {
      // 没有 OLED 时只打日志
      std::string lines[8];
      model_.render_oled_text(lines);
      std::ostringstream joined;
      for (int i = 0; i < 8; ++i) joined << lines[i] << " | ";
      RCLCPP_INFO(get_logger(), "[screen] %s", joined.str().c_str());
      model_.clear_dirty();
      return;
    }

    // INIT 屏进度条变化：只 flush 进度条所在 page（避免整屏闪烁）
    if (model_.current_screen() == ScreenId::INIT && init_partial_dirty_ &&
        init_first_render_done_) {
      // 关键：必须先把新的进度条 / 百分数画到 buffer，再 flush 局部 page
      // page 4: 百分数 row=32..40
      // page 6: 进度条 row=48..55
      char pct[8];
        std::snprintf(pct, sizeof(pct), "%3d%%", model_.state().self_test_progress);
        oled_->draw_small_text(44, 4, pct);
        oled_->render_progress_bar_thick(48, model_.state().self_test_progress);
      // 仅局部刷 page 4 和 page 6
      oled_->flush_region(4, 6);
      init_partial_dirty_ = false;
      model_.clear_dirty();
      RCLCPP_INFO(get_logger(), "[partial] INIT %d%%",
                  model_.state().self_test_progress);
      return;
    }

    // 有 OLED：先清 buffer
    oled_->clear();
    // 1) 画底部状态条（page 7）——只在 FINGER_LOGIN 和 ERROR 屏显示
    if (model_.current_screen() == ScreenId::FINGER_LOGIN ||
        model_.current_screen() == ScreenId::ERROR) {
      char header[22];
      std::snprintf(header, sizeof(header), "BAT%3u%%",
                    model_.state().battery_pct);
      oled_->draw_small_text(0, 7, header);
    }

    // 2) 根据当前屏绘制内容
    switch (model_.current_screen()) {
      case ScreenId::HOME: {
        oled_->draw_small_text(0, 0, "==HOME==");
        oled_->draw_small_text(36, 2, "STANDBY");
        oled_->draw_small_text(12, 4, "HOLD K1 START");
        oled_->draw_small_text(30, 6, "K1 DISP");
        break;
      }
      case ScreenId::INIT: {
        // 标题 + 中文"系统自检" + 进度条 + 百分数
        oled_->draw_small_text(0, 0, "=SYS CHECK=");
        oled_->draw_glyph16x16(4,  1, 0x7CFB);  // 系
        oled_->draw_glyph16x16(21, 1, 0x7EDF);  // 统
        oled_->draw_glyph16x16(38, 1, 0x81EA);  // 自
        oled_->draw_glyph16x16(55, 1, 0x68C0);  // 检
        oled_->draw_small_text(72, 2, "...");
        // 进度条 + 百分数
        char pct[8];
        std::snprintf(pct, sizeof(pct), "%3d%%", model_.state().self_test_progress);
        oled_->draw_small_text(44, 4, pct);
        oled_->render_progress_bar_thick(48, model_.state().self_test_progress);
        if (model_.state().self_test_progress >= 100) {
          oled_->draw_glyph16x16(38, 6, 0x81EA);  // 自
          oled_->draw_glyph16x16(55, 6, 0x68C0);  // 检
          oled_->draw_glyph16x16(72, 6, 0x5B8C);  // 完
          oled_->draw_glyph16x16(89, 6, 0x6210);  // 成
        }
        init_first_render_done_ = true;
        break;
      }
      case ScreenId::FINGER_LOGIN: {
        oled_->draw_small_text(0, 0, "==FINGER==");
        oled_->draw_glyph16x16(21, 1, 0x8BF7);  // 请
        oled_->draw_glyph16x16(38, 1, 0x6309);  // 按
        oled_->draw_glyph16x16(55, 1, 0x538B);  // 压
        oled_->draw_glyph16x16(72, 1, 0x6307);  // 指
        oled_->draw_glyph16x16(89, 1, 0x7EB9);  // 纹
        oled_->draw_small_text(0, 4, "PRESS SENSOR");
        break;
      }
      case ScreenId::READY: {
        oled_->draw_small_text(0, 0, "=LOGIN OK=");
        oled_->draw_glyph16x16(21, 1, 0x767B);  // 登
        oled_->draw_glyph16x16(38, 1, 0x5F55);  // 录
        oled_->draw_glyph16x16(55, 1, 0x6210);  // 成
        oled_->draw_glyph16x16(72, 1, 0x529F);  // 功
        oled_->draw_small_text(89, 2, "!");
        oled_->draw_small_text(24, 4, "READY");
        char op[24];
        std::snprintf(op, sizeof(op), "OP %s",
                      model_.state().operator_name.c_str());
        oled_->draw_small_text(0, 6, op);
        break;
      }
      case ScreenId::COUNTDOWN: {
        oled_->draw_small_text(0, 0, "==COUNTDOWN==");
        char n[8];
        std::snprintf(n, sizeof(n), "%d", model_.state().countdown_seconds);
        oled_->draw_small_text(60, 3, n);
        break;
      }
      case ScreenId::RECORDING: {
        oled_->draw_small_text(0, 0, "==RECORDING==");
        oled_->draw_dot(10, 28, 8, true);  // 红点
        oled_->draw_glyph16x16(28, 1, 0x91C7);  // 采
        oled_->draw_glyph16x16(45, 1, 0x96C6);  // 集
        oled_->draw_glyph16x16(62, 1, 0x4E2D);  // 中
        char t[16];
        const uint32_t s = model_.state().recording_elapsed_s;
        std::snprintf(t, sizeof(t), "%02u:%02u:%02u",
                      s / 3600, (s / 60) % 60, s % 60);
        oled_->draw_small_text(80, 2, t);
        oled_->draw_pause_icon(64, 44, 16);
        char sto[24];
        std::snprintf(sto, sizeof(sto), "STO%4.1fGB",
                      model_.state().storage_free_gb);
        oled_->draw_small_text(0, 6, sto);
        break;
      }
      case ScreenId::PAUSED: {
        oled_->draw_small_text(0, 0, "==PAUSED==");
        oled_->draw_glyph16x16(48, 1, 0x6682);  // 暂
        oled_->draw_glyph16x16(65, 1, 0x505C);  // 停
        // page 3-4: 显示暂停时的采集时长
        char tp[16];
        const uint32_t sp = model_.state().recording_elapsed_s;
        std::snprintf(tp, sizeof(tp), "%02u:%02u:%02u",
                      sp / 3600, (sp / 60) % 60, sp % 60);
        oled_->draw_small_text(40, 3, tp);
        // page 6-7: 大播放三角（居中）
        oled_->draw_play_icon(64, 52, 24);
        break;
      }
      case ScreenId::STOPPING: {
        oled_->draw_small_text(0, 0, "==DONE==");
        oled_->draw_glyph16x16(21, 1, 0x91C7);  // 采
        oled_->draw_glyph16x16(38, 1, 0x96C6);  // 集
        oled_->draw_glyph16x16(55, 1, 0x5B8C);  // 完
        oled_->draw_glyph16x16(72, 1, 0x6210);  // 成
        char td[16];
        const uint32_t sd = model_.state().recording_elapsed_s;
        std::snprintf(td, sizeof(td), "%02u:%02u:%02u",
                      sd / 3600, (sd / 60) % 60, sd % 60);
        oled_->draw_small_text(40, 4, td);
        oled_->draw_small_text(16, 6, "HOLD K1 HOME");
        break;
      }
      case ScreenId::ERROR: {
        oled_->draw_small_text(0, 0, "==ERROR==");
        oled_->draw_glyph16x16(48, 1, 0x5F02);  // 异
        oled_->draw_glyph16x16(65, 1, 0x5E38);  // 常
        oled_->draw_small_text(0, 4,
            model_.state().alert_message.empty() ? "Check devices"
                                                 : model_.state().alert_message);
        oled_->draw_button(48, "RETRY");
        break;
      }
    }

    // 3) 刷到 OLED
    if (!oled_->flush_buffer() && !oled_error_logged_) {
      RCLCPP_WARN(get_logger(), "OLED flush failed: %s",
                  oled_->last_error().c_str());
      oled_error_logged_ = true;
    }

    // 4) 同时打日志用于无屏调试
    std::string lines[8];
    model_.render_oled_text(lines);
    std::ostringstream joined;
    for (int i = 0; i < 8; ++i) joined << lines[i] << " | ";
    RCLCPP_INFO(get_logger(), "[screen] %s", joined.str().c_str());
    model_.clear_dirty();
  }

  ScreenModel model_;
  std::unique_ptr<OledDisplay> oled_;
  bool oled_error_logged_ = false;
  bool recording_started_ = false;
  rclcpp::Time recording_start_;
  uint32_t last_rendered_recording_s_ = UINT32_MAX;
  uint64_t ready_started_ns_ = 0;       // READY 屏锁定开始时间
  uint64_t init_timeout_ns_ = 0;        // INIT 屏超时计时
  bool pending_recording_ = false;       // READY 屏期间 RECORDING 来过
  bool init_partial_dirty_ = false;     // INIT 屏只刷进度条 page
  bool init_first_render_done_ = false; // INIT 屏首帧是否已完整画过
  size_t init_max_items_ = 0;            // INIT 屏已收到的最大 diagnostics item 数
  uint32_t paused_elapsed_s_ = 0;
  std::set<std::string> online_devices_;
  bool oled_on_ = true;  // OLED 当前开关状态
  bool flow_active_ = false;

  rclcpp::Subscription<edge_agent_msgs::msg::SessionState>::SharedPtr session_sub_;
  rclcpp::Subscription<edge_agent_msgs::msg::DeviceStatus>::SharedPtr status_sub_;
  rclcpp::Subscription<edge_agent_msgs::msg::ClockSync>::SharedPtr clock_sub_;
  rclcpp::Subscription<diagnostic_msgs::msg::DiagnosticArray>::SharedPtr diagnostics_sub_;
  rclcpp::Subscription<edge_agent_msgs::msg::SystemAlert>::SharedPtr alert_sub_;
  rclcpp::Subscription<edge_agent_msgs::msg::ButtonEvent>::SharedPtr button_sub_;
  rclcpp::Subscription<std_msgs::msg::String>::SharedPtr flow_state_sub_;
  rclcpp::Subscription<std_msgs::msg::String>::SharedPtr cloud_upload_state_sub_;
  rclcpp::Subscription<std_msgs::msg::Bool>::SharedPtr finger_sub_;
  rclcpp::Subscription<std_msgs::msg::String>::SharedPtr fp_operator_sub_;
  std::string fp_operator_ = "op001";
  rclcpp::Publisher<edge_agent_msgs::msg::SystemAlert>::SharedPtr alert_pub_;
  rclcpp::Publisher<edge_agent_msgs::msg::SessionState>::SharedPtr session_state_pub_;
  rclcpp::Client<rosbag2_interfaces::srv::Pause>::SharedPtr bag_pause_client_;
  rclcpp::Client<rosbag2_interfaces::srv::Resume>::SharedPtr bag_resume_client_;
  rclcpp::Client<rosbag2_interfaces::srv::Stop>::SharedPtr bag_stop_client_;

  // 按键处理
  void handle_k1_long_press();
  void handle_k1_short_press();
  void handle_k2_short_press();
  void handle_k2_long_press();
  void handle_k3_short_press();
  void handle_k4_short_press();
  bool request_bag_pause();
  bool request_bag_resume();
  bool request_bag_stop();
  void publish_session_state(uint8_t state);
  rclcpp::TimerBase::SharedPtr timer_;
};

void UiNode::handle_k1_long_press() {
  RCLCPP_INFO(get_logger(),
              "K1 LONG PRESS observed by UI, delegated to flow_control_node (screen=%d)",
              (int)model_.current_screen());
}

void UiNode::handle_k4_short_press() {
  oled_on_ = !oled_on_;
  if (oled_ && oled_->is_open()) {
    if (oled_on_) {
      oled_->set_display_enabled(true);
      model_.force_redraw();  // 强制下一帧重画屏
      RCLCPP_INFO(get_logger(), "K1 SHORT PRESS -> DISPLAY ON");
    } else {
      oled_->set_display_enabled(false);
      RCLCPP_INFO(get_logger(), "K1 SHORT PRESS -> DISPLAY OFF");
    }
  }
}

bool UiNode::request_bag_pause() {
  if (!bag_pause_client_->wait_for_service(std::chrono::milliseconds(500))) {
    RCLCPP_ERROR(get_logger(), "K2 PAUSE failed: /zing1_bag_recorder/pause unavailable");
    model_.show_transient("REC ERR", 1500);
    return false;
  }
  bag_pause_client_->async_send_request(
      std::make_shared<rosbag2_interfaces::srv::Pause::Request>());
  return true;
}

bool UiNode::request_bag_resume() {
  if (!bag_resume_client_->wait_for_service(std::chrono::milliseconds(500))) {
    RCLCPP_ERROR(get_logger(), "K2 START/RESUME failed: /zing1_bag_recorder/resume unavailable");
    model_.show_transient("REC ERR", 1500);
    return false;
  }
  bag_resume_client_->async_send_request(
      std::make_shared<rosbag2_interfaces::srv::Resume::Request>());
  return true;
}

bool UiNode::request_bag_stop() {
  if (!bag_stop_client_->wait_for_service(std::chrono::milliseconds(500))) {
    RCLCPP_ERROR(get_logger(), "K2 STOP failed: /zing1_bag_recorder/stop unavailable");
    model_.show_transient("REC ERR", 1500);
    return false;
  }
  bag_stop_client_->async_send_request(
      std::make_shared<rosbag2_interfaces::srv::Stop::Request>());
  return true;
}

void UiNode::publish_session_state(uint8_t state) {
  auto msg = std::make_unique<edge_agent_msgs::msg::SessionState>();
  msg->state = state;
  msg->operator_id = model_.state().operator_name;
  session_state_pub_->publish(std::move(msg));
}

void UiNode::handle_k2_short_press() {
  using edge_agent_msgs::msg::SessionState;
  switch (model_.current_screen()) {
    case ScreenId::RECORDING:
      if (recording_started_) {
        if (!request_bag_pause()) return;
        publish_session_state(SessionState::STATE_PAUSED);
        RCLCPP_INFO(get_logger(), "K2 SHORT PRESS -> PAUSE CAPTURE");
      } else {
        if (!request_bag_resume()) return;
        publish_session_state(SessionState::STATE_RECORDING);
        RCLCPP_INFO(get_logger(), "K2 SHORT PRESS -> START CAPTURE");
      }
      break;
    case ScreenId::PAUSED:
      if (!request_bag_resume()) return;
      publish_session_state(SessionState::STATE_RECORDING);
      RCLCPP_INFO(get_logger(), "K2 SHORT PRESS -> RESUME CAPTURE");
      break;
    default:
      RCLCPP_INFO(get_logger(), "K2 SHORT PRESS ignored, screen=%d",
                  (int)model_.current_screen());
      break;
  }
}

void UiNode::handle_k2_long_press() {
  using edge_agent_msgs::msg::SessionState;
  switch (model_.current_screen()) {
    case ScreenId::RECORDING:
    case ScreenId::PAUSED:
      if (!request_bag_stop()) return;
      paused_elapsed_s_ = elapsed_recording_seconds();
      recording_started_ = false;
      model_.set_recording_elapsed(paused_elapsed_s_);
      publish_session_state(SessionState::STATE_STOPPING);
      RCLCPP_INFO(get_logger(), "K2 LONG PRESS -> STOP CAPTURE");
      break;
    default:
      RCLCPP_INFO(get_logger(), "K2 LONG PRESS ignored, screen=%d",
                  (int)model_.current_screen());
      break;
  }
}

void UiNode::handle_k3_short_press() {
  using edge_agent_msgs::msg::SessionState;
  auto msg = std::make_unique<SessionState>();
  msg->operator_id = model_.state().operator_name;
  switch (model_.current_screen()) {
    case ScreenId::RECORDING:
      msg->state = SessionState::STATE_PAUSED;
      session_state_pub_->publish(std::move(msg));
      RCLCPP_INFO(get_logger(), "K3 SHORT PRESS -> PAUSE");
      break;
    case ScreenId::PAUSED:
      msg->state = SessionState::STATE_RECORDING;
      session_state_pub_->publish(std::move(msg));
      RCLCPP_INFO(get_logger(), "K3 SHORT PRESS -> RESUME");
      break;
    default:
      RCLCPP_INFO(get_logger(), "K3 SHORT PRESS (当前屏不支持暂停/恢复, screen=%d)",
                  (int)model_.current_screen());
      break;
  }
}

void UiNode::handle_k1_short_press() {
  RCLCPP_INFO(get_logger(), "K1 SHORT PRESS -> context action");
  // 当前屏上下文的 K1 短按动作：
  //   FINGER_LOGIN -> 模拟指纹 OK，切到 READY 屏
  //   RECORDING/PAUSED/STOPPING/ERROR 暂时只打日志
  switch (model_.current_screen()) {
    case ScreenId::FINGER_LOGIN:
      // 直接调 set_operator 模拟"指纹识别通过"
      model_.set_operator("operator");
      break;
    case ScreenId::READY:
    case ScreenId::RECORDING:
    case ScreenId::PAUSED:
    case ScreenId::STOPPING:
    case ScreenId::ERROR:
    case ScreenId::INIT:
    case ScreenId::HOME:
    default:
      // 其他屏的 K1 短按语义待后续定义
      break;
  }
}

}  // namespace ui

int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<ui::UiNode>());
  rclcpp::shutdown();
  return 0;
}
