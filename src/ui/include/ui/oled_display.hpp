// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#ifndef UI__OLED_DISPLAY_HPP_
#define UI__OLED_DISPLAY_HPP_

#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>

namespace ui {

// 单色 128x64 OLED 显示屏驱动，控制器 SH1106 / SSD1306 兼容。
// 内部 framebuffer 1 bit / pixel，写一次整屏到 I2C 设备。
class OledDisplay {
 public:
  OledDisplay(std::string device, uint8_t address, int column_offset);
  ~OledDisplay();

  OledDisplay(const OledDisplay&) = delete;
  OledDisplay& operator=(const OledDisplay&) = delete;

  bool open();
  bool is_open() const { return fd_ >= 0; }
  const std::string& last_error() const { return last_error_; }

  // 高级渲染接口 ------------------------------------------------------------
  // 清屏后写入纯文本（5x7 英文小字 / 8x8 中文，每字符宽 6/9 像素）。
  // text 自动按屏幕宽度换行，超长行截断。每行字符间 1 像素列间隔。
  bool render_lines(const std::vector<std::string>& lines);
  bool clear();

  // 进度条：第 row 像素行（0..63）画一条横跨整屏宽度的进度条。
  // pct 范围 0..100，0 画空条，100 画满条。
  bool render_progress_bar(int row, int pct);
  // 加粗进度条（2 像素高），用于 self_test 屏
  bool render_progress_bar_thick(int row, int pct);

  // 局部刷新：仅写 [page_start..page_end] 区间到 OLED（包含 buffer 内对应字节）。
  // 其它 page 保持原状。用于 INIT 自检屏只刷进度条行时避免全屏闪烁。
  bool flush_region(int page_start, int page_end);

  // 开关显示（不发 clear，保留 buffer 内容）
  void set_display_enabled(bool enabled);

  // 手动绘制时用：把内部 buffer 一次性写给 OLED
  bool flush_buffer();

  // 单字符 / 字符串绘制到任意像素坐标。
  // x 单位是像素列，y 是 8-bit page 行（0..7）。
  // 返回 true 表示成功（坐标越界或设备未打开返回 false）。
  bool draw_small_text(int x, int page, const std::string& text);
  bool draw_small_text_shaded(int x, int page, const std::string& text);

  // 8x8 中文字模（项目用到的 30 个字 GB2312 子集，竖置 8 行 × 横置 8 列）。
  // 调用：draw_glyph8x8(列像素, page, '请')，一页能装 16 个汉字（128/8）。
  bool draw_glyph8x8(int x, int page, uint16_t cp);

  // 16x16 中文字模：跨 2 个 page（top_page, top_page+1），每列 2 字节。
  // 调用：draw_glyph16x16(列像素, top_page, '请')。
  bool draw_glyph16x16(int x, int top_page, uint16_t cp);

  // 8x16 大字形数字（用于大百分数、倒计时），用 2 个 page 高度。
  bool draw_big_number(int x, int top_page, const std::string& digits);

  // 内置图形 ----------------------------------------------------------------
  // 居中画一个圆角矩形反白"按钮"，文字是 caption。
  // row 0..6（按钮高度 2 page = 16 px），caption 居中显示。
  bool draw_button(int row, const std::string& caption);

  // 播放三角（右指）、暂停（两条竖线）、停止（实心方块）、红点（圆形）。
  // cx / cy 是中心坐标（像素），size 约 8 像素。
  bool draw_play_icon(int cx, int cy, int size);
  bool draw_pause_icon(int cx, int cy, int size);
  bool draw_stop_icon(int cx, int cy, int size);
  bool draw_dot(int cx, int cy, int size, bool filled = true);

  // 反相水平条带（用作高亮选中行 / 标题栏反白）。
  // 范围：page..page+pages-1，全宽 128 列。
  bool fill_rect(int x, int y, int w, int h);

 private:
  bool write_command(uint8_t command);
  bool write_data(const uint8_t* data, size_t size);
  bool init();
  void set_error(const std::string& error);
  bool flush();
  void reset_buffer();
  // 旧 ASCII 字符渲染（render_lines 用），保留供兼容
  void draw_text(int x, int row, const std::string& text);
  void draw_char(int x, int row, char c);

  std::string device_;
  uint8_t address_;
  int column_offset_;
  int fd_ = -1;
  std::string last_error_;
  std::vector<uint8_t> buffer_;
};

}  // namespace ui

#endif  // UI__OLED_DISPLAY_HPP_
