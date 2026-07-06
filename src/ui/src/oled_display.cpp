// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "ui/oled_display.hpp"
#include "ui/cn_font_8x8.hpp"
#include "ui/cn_font_16x16.hpp"

#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cctype>
#include <cstring>
#include <utility>

namespace ui {
namespace {

constexpr int kWidth = 128;
constexpr int kPages = 8;      // SH1106 128x64 (8 page × 8 行 = 64 行)
constexpr int kPageBytes = kWidth;

const std::array<uint8_t, 5>& GlyphFor(char input) {
  static const std::array<uint8_t, 5> space{0x00, 0x00, 0x00, 0x00, 0x00};
  static const std::array<uint8_t, 5> bang{0x00, 0x00, 0x5F, 0x00, 0x00};
  static const std::array<uint8_t, 5> percent{0x23, 0x13, 0x08, 0x64, 0x62};
  static const std::array<uint8_t, 5> dash{0x08, 0x08, 0x08, 0x08, 0x08};
  static const std::array<uint8_t, 5> dot{0x00, 0x60, 0x60, 0x00, 0x00};
  static const std::array<uint8_t, 5> slash{0x20, 0x10, 0x08, 0x04, 0x02};
  static const std::array<uint8_t, 5> colon{0x00, 0x36, 0x36, 0x00, 0x00};
  static const std::array<uint8_t, 5> lbracket{0x00, 0x7F, 0x41, 0x41, 0x00};
  static const std::array<uint8_t, 5> rbracket{0x00, 0x41, 0x41, 0x7F, 0x00};
  static const std::array<uint8_t, 5> unknown{0x7F, 0x41, 0x5D, 0x41, 0x7F};

  static const std::array<std::array<uint8_t, 5>, 10> digits{{
      {{0x3E, 0x51, 0x49, 0x45, 0x3E}},
      {{0x00, 0x42, 0x7F, 0x40, 0x00}},
      {{0x42, 0x61, 0x51, 0x49, 0x46}},
      {{0x21, 0x41, 0x45, 0x4B, 0x31}},
      {{0x18, 0x14, 0x12, 0x7F, 0x10}},
      {{0x27, 0x45, 0x45, 0x45, 0x39}},
      {{0x3C, 0x4A, 0x49, 0x49, 0x30}},
      {{0x01, 0x71, 0x09, 0x05, 0x03}},
      {{0x36, 0x49, 0x49, 0x49, 0x36}},
      {{0x06, 0x49, 0x49, 0x29, 0x1E}},
  }};

  static const std::array<std::array<uint8_t, 5>, 26> letters{{
      {{0x7E, 0x11, 0x11, 0x11, 0x7E}},
      {{0x7F, 0x49, 0x49, 0x49, 0x36}},
      {{0x3E, 0x41, 0x41, 0x41, 0x22}},
      {{0x7F, 0x41, 0x41, 0x22, 0x1C}},
      {{0x7F, 0x49, 0x49, 0x49, 0x41}},
      {{0x7F, 0x09, 0x09, 0x09, 0x01}},
      {{0x3E, 0x41, 0x49, 0x49, 0x7A}},
      {{0x7F, 0x08, 0x08, 0x08, 0x7F}},
      {{0x00, 0x41, 0x7F, 0x41, 0x00}},
      {{0x20, 0x40, 0x41, 0x3F, 0x01}},
      {{0x7F, 0x08, 0x14, 0x22, 0x41}},
      {{0x7F, 0x40, 0x40, 0x40, 0x40}},
      {{0x7F, 0x02, 0x0C, 0x02, 0x7F}},
      {{0x7F, 0x04, 0x08, 0x10, 0x7F}},
      {{0x3E, 0x41, 0x41, 0x41, 0x3E}},
      {{0x7F, 0x09, 0x09, 0x09, 0x06}},
      {{0x3E, 0x41, 0x51, 0x21, 0x5E}},
      {{0x7F, 0x09, 0x19, 0x29, 0x46}},
      {{0x46, 0x49, 0x49, 0x49, 0x31}},
      {{0x01, 0x01, 0x7F, 0x01, 0x01}},
      {{0x3F, 0x40, 0x40, 0x40, 0x3F}},
      {{0x1F, 0x20, 0x40, 0x20, 0x1F}},
      {{0x3F, 0x40, 0x38, 0x40, 0x3F}},
      {{0x63, 0x14, 0x08, 0x14, 0x63}},
      {{0x07, 0x08, 0x70, 0x08, 0x07}},
      {{0x61, 0x51, 0x49, 0x45, 0x43}},
  }};

  const char c = static_cast<char>(std::toupper(static_cast<unsigned char>(input)));
  if (c >= '0' && c <= '9') return digits[static_cast<size_t>(c - '0')];
  if (c >= 'A' && c <= 'Z') return letters[static_cast<size_t>(c - 'A')];
  switch (c) {
    case ' ': return space;
    case '!': return bang;
    case '%': return percent;
    case '-': return dash;
    case '.': return dot;
    case '/': return slash;
    case ':': return colon;
    case '[': return lbracket;
    case ']': return rbracket;
    default: return unknown;
  }
}

}  // namespace

OledDisplay::OledDisplay(std::string device, uint8_t address, int column_offset)
    : device_(std::move(device)),
      address_(address),
      column_offset_(column_offset),
      buffer_(kWidth * kPages, 0) {}

OledDisplay::~OledDisplay() {
  if (fd_ >= 0) {
    ::close(fd_);
  }
}

bool OledDisplay::open() {
  if (fd_ >= 0) return true;

  fd_ = ::open(device_.c_str(), O_RDWR);
  if (fd_ < 0) {
    set_error("open " + device_ + ": " + std::strerror(errno));
    return false;
  }

  if (::ioctl(fd_, I2C_SLAVE, address_) < 0) {
    set_error("ioctl I2C_SLAVE: " + std::string(std::strerror(errno)));
    ::close(fd_);
    fd_ = -1;
    return false;
  }

  // 给 OLED 100ms 启动时间（板子上电、bus 稳定）
  usleep(100000);

  // init() 偶发返回 false（i2c 总线或 OLED 刚复位还没稳定），重试 5 次
  for (int attempt = 0; attempt < 5; ++attempt) {
    if (init() && clear()) {
      return true;
    }
    usleep(100000);  // 100ms
  }
  ::close(fd_);
  fd_ = -1;
  return false;
}

bool OledDisplay::render_lines(const std::vector<std::string>& lines) {
  // 旧 API 保留：纯文本按 5x7 字符 + 1 列间隔写入，每行最多 kWidth/6 字符。
  if (!is_open()) return false;
  reset_buffer();
  const size_t count = std::min(lines.size(), static_cast<size_t>(kPages));
  for (size_t row = 0; row < count; ++row) {
    draw_text(0, static_cast<int>(row), lines[row]);
  }
  return flush();
}

bool OledDisplay::flush_buffer() {
  if (!is_open()) return false;
  return flush();
}

void OledDisplay::set_display_enabled(bool enabled) {
  if (!is_open()) return;
  write_command(enabled ? 0xAF : 0xAE);
}

bool OledDisplay::flush_region(int page_start, int page_end) {
  if (!is_open()) return false;
  if (page_start < 0) page_start = 0;
  if (page_end >= kPages) page_end = kPages - 1;
  if (page_end < page_start) return false;
  for (int page = page_start; page <= page_end; ++page) {
    const int column = std::max(0, column_offset_);
    if (!write_command(static_cast<uint8_t>(0xB0 + page))) return false;
    if (!write_command(static_cast<uint8_t>(0x00 + (column & 0x0F)))) return false;
    if (!write_command(static_cast<uint8_t>(0x10 + ((column >> 4) & 0x0F)))) return false;
    if (!write_data(buffer_.data() + page * kPageBytes, kPageBytes)) return false;
  }
  return true;
}

bool OledDisplay::clear() {
  if (!is_open()) return false;
  reset_buffer();
  return flush();
}

bool OledDisplay::write_command(uint8_t command) {
  const uint8_t packet[2] = {0x00, command};
  if (::write(fd_, packet, sizeof(packet)) != static_cast<ssize_t>(sizeof(packet))) {
    set_error("i2c command write: " + std::string(std::strerror(errno)));
    return false;
  }
  return true;
}

bool OledDisplay::write_data(const uint8_t* data, size_t size) {
  std::array<uint8_t, 17> packet{};
  packet[0] = 0x40;
  size_t offset = 0;
  while (offset < size) {
    const size_t n = std::min<size_t>(16, size - offset);
    std::copy(data + offset, data + offset + n, packet.begin() + 1);
    if (::write(fd_, packet.data(), n + 1) != static_cast<ssize_t>(n + 1)) {
      set_error("i2c data write: " + std::string(std::strerror(errno)));
      return false;
    }
    offset += n;
  }
  return true;
}

bool OledDisplay::init() {
  const uint8_t commands[] = {
      0xAE,        // display off
      0xD5, 0x80,  // display clock
      0xA8, 0x3F,  // multiplex 1/64
      0xD3, 0x00,  // display offset
      0x40,        // start line
      0xAD, 0x8B,  // SH1106 DC-DC on
      0xA1,        // segment remap
      0xC8,        // COM scan direction
      0xDA, 0x12,  // COM pins
      0x81, 0xCF,  // contrast
      0xD9, 0xF1,  // pre-charge
      0xDB, 0x40,  // vcomh
      0xA4,        // resume RAM content
      0xA6,        // normal display
      0xAF,        // display on
  };

  for (uint8_t command : commands) {
    if (!write_command(command)) return false;
  }
  return true;
}

void OledDisplay::draw_text(int x, int row, const std::string& text) {
  for (char c : text) {
    if (x > kWidth - 6) break;
    draw_char(x, row, c);
    x += 6;
  }
}

void OledDisplay::draw_char(int x, int row, char c) {
  if (row < 0 || row >= kPages || x < 0 || x >= kWidth) return;
  const auto& glyph = GlyphFor(c);
  const int base = row * kPageBytes;
  for (int i = 0; i < 5; ++i) {
    const int col = x + i;
    if (col >= 0 && col < kWidth) {
      buffer_[static_cast<size_t>(base + col)] = glyph[static_cast<size_t>(i)];
    }
  }
}

void OledDisplay::reset_buffer() {
  std::fill(buffer_.begin(), buffer_.end(), 0);
}

bool OledDisplay::flush() {
  for (int page = 0; page < kPages; ++page) {
    const int column = std::max(0, column_offset_);
    if (!write_command(static_cast<uint8_t>(0xB0 + page))) return false;
    if (!write_command(static_cast<uint8_t>(0x00 + (column & 0x0F)))) return false;
    if (!write_command(static_cast<uint8_t>(0x10 + ((column >> 4) & 0x0F)))) return false;
    if (!write_data(buffer_.data() + page * kPageBytes, kPageBytes)) return false;
  }
  return true;
}

void OledDisplay::set_error(const std::string& error) {
  last_error_ = error;
}

// === 新增方法实现（5 个核心屏用到的图形原语） ============================

bool OledDisplay::draw_small_text(int x, int page, const std::string& text) {
  if (!is_open()) return false;
  if (page < 0 || page >= kPages) return false;
  // 5x7 字符：每字符 5 字节（每字节 1 列，bit 0..6 = y 0..6）。
  // 1 像素列间隔 = 6 像素每字符。
  for (char c : text) {
    if (x > kWidth - 6) break;
    if (c & 0x80) {
      // UTF-8 多字节字符在文本流中跳过（用 draw_glyph8x8 单独画）
      continue;
    }
    const auto& g = GlyphFor(c);
    for (int col = 0; col < 5; ++col) {
      if (x + col < 0 || x + col >= kWidth) continue;
      buffer_[static_cast<size_t>(page * kPageBytes + (x + col))] = g[col];
    }
    x += 6;
  }
  return true;
}

bool OledDisplay::draw_small_text_shaded(int x, int page, const std::string& text) {
  if (!is_open()) return false;
  if (page < 0 || page >= kPages) return false;
  // 反白：先填满背景（page 行的 0..6 bit），再写黑字
  for (int xi = x; xi < x + static_cast<int>(text.size()) * 6 && xi < kWidth; ++xi) {
    if (xi < 0) continue;
    buffer_[static_cast<size_t>(page * kPageBytes + xi)] = 0x7F;  // 7 bit fill (y 0..6)
  }
  for (size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (c & 0x80) continue;
    const int cx = x + static_cast<int>(i) * 6;
    if (cx < 0 || cx >= kWidth - 5) continue;
    const auto& g = GlyphFor(c);
    for (int col = 0; col < 5; ++col) {
      const uint8_t col_byte = (~g[col]) & 0x7F;
      buffer_[static_cast<size_t>(page * kPageBytes + (cx + col))] = col_byte;
    }
  }
  return true;
}

bool OledDisplay::draw_glyph8x8(int x, int page, uint16_t cp) {
  if (!is_open()) return false;
  if (page < 0 || page >= kPages) return false;
  if (x < 0 || x > kWidth - 8) return false;
  // 查字模表
  for (int i = 0; i < kCnFont8x8Count; ++i) {
    if (kCnFont8x8[i].cp == cp) {
      for (int col = 0; col < 8; ++col) {
        buffer_[static_cast<size_t>(page * kPageBytes + (x + col))] = kCnFont8x8[i].cols[col];
      }
      return true;
    }
  }
  // 未找到，画全黑方块
  for (int col = 0; col < 8; ++col) {
    buffer_[static_cast<size_t>(page * kPageBytes + (x + col))] = 0xFF;
  }
  return true;
}

bool OledDisplay::draw_glyph16x16(int x, int top_page, uint16_t cp) {
  if (!is_open()) return false;
  if (top_page < 0 || top_page + 1 >= kPages) return false;
  if (x < 0 || x > kWidth - 16) return false;
  for (int i = 0; i < kCnFont16x16Count; ++i) {
    if (kCnFont16x16[i].cp == cp) {
      for (int col = 0; col < 16; ++col) {
        const uint8_t hi = kCnFont16x16[i].bytes[col * 2];
        const uint8_t lo = kCnFont16x16[i].bytes[col * 2 + 1];
        buffer_[static_cast<size_t>(top_page * kPageBytes + (x + col))] = hi;
        buffer_[static_cast<size_t>((top_page + 1) * kPageBytes + (x + col))] = lo;
      }
      return true;
    }
  }
  // 未找到画全黑方块
  for (int col = 0; col < 16; ++col) {
    buffer_[static_cast<size_t>(top_page * kPageBytes + (x + col))] = 0xFF;
    buffer_[static_cast<size_t>((top_page + 1) * kPageBytes + (x + col))] = 0xFF;
  }
  return true;
}

bool OledDisplay::draw_big_number(int x, int top_page, const std::string& digits) {
  // 8x16 大数字：用 5x7 字符的上下两行拼起来，模拟"大字号"
  if (!is_open()) return false;
  if (top_page < 0 || top_page + 1 >= kPages) return false;
  for (size_t i = 0; i < digits.size(); ++i) {
    const int cx = x + static_cast<int>(i) * 8;
    if (cx < 0 || cx >= kWidth - 6) continue;
    const char c = digits[i];
    if (c & 0x80) continue;
    const auto& g = GlyphFor(c);
    // 上面 page：取 5x7 字符
    for (int col = 0; col < 5; ++col) {
      buffer_[static_cast<size_t>(top_page * kPageBytes + (cx + col))] = g[col];
      // 下面 page：再画一遍稍微偏下，制造粗体效果
      buffer_[static_cast<size_t>((top_page + 1) * kPageBytes + (cx + col))] = g[col];
    }
  }
  return true;
}

bool OledDisplay::render_progress_bar(int row, int pct) {
  if (!is_open()) return false;
  if (row < 0 || row >= 64) return false;
  const int page = row / 8;
  const uint8_t bit = 1 << (row % 8);
  // 进度条宽 100 像素，左右各 14 像素留白
  const int x0 = 14;
  const int x1 = 113;
  pct = std::clamp(pct, 0, 100);
  const int filled = (x1 - x0) * pct / 100;
  for (int xi = x0; xi <= x1; ++xi) {
    if (xi < 0 || xi >= kWidth) continue;
    if (xi <= x0 + filled) {
      buffer_[static_cast<size_t>(page * kPageBytes + xi)] |= bit;
    }
  }
  return true;
}

bool OledDisplay::render_progress_bar_thick(int row, int pct) {
  if (!is_open()) return false;
  if (row < 0 || row + 1 >= 64) return false;
  // 加粗：连续 2 行都填满 (例如 row=48 → page 6, row=49 → page 6，但 page 6 占 y 48..55，已经 2 行；改为 3 行高更醒目)
  const int x0 = 14;
  const int x1 = 113;
  pct = std::clamp(pct, 0, 100);
  const int filled = (x1 - x0) * pct / 100;
  for (int dx = 0; dx <= x1 - x0; ++dx) {
    const int xi = x0 + dx;
    if (xi < 0 || xi >= kWidth) continue;
    const bool on = dx <= filled;
    // 填 3 个相邻行 (row, row+1, row+2)
    for (int dy = 0; dy < 3; ++dy) {
      const int yi = row + dy;
      if (yi < 0 || yi >= 64) continue;
      const int page = yi / 8;
      const uint8_t bit = 1 << (yi % 8);
      if (on) {
        buffer_[static_cast<size_t>(page * kPageBytes + xi)] |= bit;
      } else {
        buffer_[static_cast<size_t>(page * kPageBytes + xi)] &= ~bit;
      }
    }
  }
  return true;
}

bool OledDisplay::fill_rect(int x, int y, int w, int h) {
  if (!is_open()) return false;
  if (w <= 0 || h <= 0) return false;
  for (int dy = 0; dy < h; ++dy) {
    const int yi = y + dy;
    if (yi < 0 || yi >= 64) continue;
    const int page = yi / 8;
    const uint8_t bit = 1 << (yi % 8);
    for (int dx = 0; dx < w; ++dx) {
      const int xi = x + dx;
      if (xi < 0 || xi >= kWidth) continue;
      buffer_[static_cast<size_t>(page * kPageBytes + xi)] |= bit;
    }
  }
  return true;
}

bool OledDisplay::draw_button(int row, const std::string& caption) {
  if (!is_open()) return false;
  if (row < 0 || row + 16 > 64) return false;
  // 圆角矩形反白按钮：宽 100 px 高 16 px，居中（y 0..15 跨 2 个 page）
  const int x0 = 14, x1 = 114;
  const int y0 = row;
  // 先画白底（fill_rect 内部使用 |，要先把目标区域清零）
  for (int dy = 0; dy < 16; ++dy) {
    const int yi = y0 + dy;
    if (yi < 0 || yi >= 64) continue;
    const int page = yi / 8;
    for (int xi = x0; xi < x1; ++xi) {
      if (xi < 0 || xi >= kWidth) continue;
      const uint8_t bit = 1 << (yi % 8);
      buffer_[static_cast<size_t>(page * kPageBytes + xi)] |= bit;
    }
  }
  // 挖空中间（黑底文字区）—— 把 y0+2..y1-2 中间 12 行擦掉
  for (int dy = 2; dy < 14; ++dy) {
    const int yi = y0 + dy;
    const int page = yi / 8;
    for (int xi = x0 + 2; xi < x1 - 2; ++xi) {
      const uint8_t bit = 1 << (yi % 8);
      buffer_[static_cast<size_t>(page * kPageBytes + xi)] &= ~bit;
    }
  }
  // 画黑字
  const int char_w = 6;
  const int text_w = static_cast<int>(caption.size()) * char_w;
  const int text_x = (kWidth - text_w) / 2;
  // 文字垂直居中在按钮内
  for (size_t i = 0; i < caption.size(); ++i) {
    const char c = caption[i];
    if (c & 0x80) continue;
    const int cx = text_x + static_cast<int>(i) * char_w;
    if (cx < 0 || cx >= kWidth - 5) continue;
    const auto& g = GlyphFor(c);
    // 文字画在按钮 y 中心 1 page = (y0+4..y0+10)
    // 简单处理：把 5x7 字符画在 (y0+4) 开始的 page
    // 5x7 字符占据 7 行，正好填 1 page 的 0..6 bit
    const int text_page = (y0 + 4) / 8;
    for (int col = 0; col < 5; ++col) {
      const uint8_t col_byte = g[col] & 0x7F;
      // 文字位置要清空再写（避免边框影响）
      buffer_[static_cast<size_t>(text_page * kPageBytes + (cx + col))] = col_byte;
    }
  }
  return true;
}

bool OledDisplay::draw_play_icon(int cx, int cy, int size) {
  if (!is_open()) return false;
  // 三角右指
  const int half = size / 2;
  for (int dy = -half; dy <= half; ++dy) {
    const int row = cy + dy;
    if (row < 0 || row >= 64) continue;
    const int w = half - std::abs(dy);
    for (int dx = 0; dx <= w; ++dx) {
      const int col = cx + dx;
      if (col < 0 || col >= kWidth) continue;
      const int page = row / 8;
      buffer_[static_cast<size_t>(page * kPageBytes + col)] |= 1 << (row % 8);
    }
  }
  return true;
}

bool OledDisplay::draw_pause_icon(int cx, int cy, int size) {
  if (!is_open()) return false;
  const int half = size / 2;
  const int bar_w = std::max(2, size / 6);
  const int gap = std::max(2, size / 4);
  for (int dy = -half; dy <= half; ++dy) {
    const int row = cy + dy;
    if (row < 0 || row >= 64) continue;
    const int page = row / 8;
    const uint8_t bit = 1 << (row % 8);
    // 左竖条
    for (int dx = -gap / 2 - bar_w; dx < -gap / 2; ++dx) {
      const int col = cx + dx;
      if (col < 0 || col >= kWidth) continue;
      buffer_[static_cast<size_t>(page * kPageBytes + col)] |= bit;
    }
    // 右竖条
    for (int dx = gap / 2; dx < gap / 2 + bar_w; ++dx) {
      const int col = cx + dx;
      if (col < 0 || col >= kWidth) continue;
      buffer_[static_cast<size_t>(page * kPageBytes + col)] |= bit;
    }
  }
  return true;
}

bool OledDisplay::draw_stop_icon(int cx, int cy, int size) {
  if (!is_open()) return false;
  const int half = size / 2;
  for (int dy = -half; dy <= half; ++dy) {
    const int row = cy + dy;
    if (row < 0 || row >= 64) continue;
    const int page = row / 8;
    const uint8_t bit = 1 << (row % 8);
    for (int dx = -half; dx <= half; ++dx) {
      const int col = cx + dx;
      if (col < 0 || col >= kWidth) continue;
      buffer_[static_cast<size_t>(page * kPageBytes + col)] |= bit;
    }
  }
  return true;
}

bool OledDisplay::draw_dot(int cx, int cy, int size, bool filled) {
  if (!is_open()) return false;
  const int r = size / 2;
  for (int dy = -r; dy <= r; ++dy) {
    const int row = cy + dy;
    if (row < 0 || row >= 64) continue;
    const int page = row / 8;
    for (int dx = -r; dx <= r; ++dx) {
      const int col = cx + dx;
      if (col < 0 || col >= kWidth) continue;
      const bool inside = (dx * dx + dy * dy) <= r * r;
      if (filled && inside) {
        buffer_[static_cast<size_t>(page * kPageBytes + col)] |= 1 << (row % 8);
      } else if (!filled) {
        // 描边
        if (std::abs(dx * dx + dy * dy - r * r) <= r) {
          buffer_[static_cast<size_t>(page * kPageBytes + col)] |= 1 << (row % 8);
        }
      }
    }
  }
  return true;
}

}  // namespace ui
