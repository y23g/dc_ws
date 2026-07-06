// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// UartIo 抽象基类 + factory. Zw101Driver 通过此接口收发数据, 不直接依赖 termios.
// 测试时可以用 mock UartIo 或 PTY 实现替代真实 /dev/ttyUSB0.
#ifndef AUTH__ZW101_UART_HPP_
#define AUTH__ZW101_UART_HPP_

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace auth {

class UartIo {
 public:
  virtual ~UartIo() = default;
  virtual bool write(const std::vector<uint8_t>& data) = 0;
  // 阻塞读取 (timeout_ms) 或返回已读到的所有字节
  virtual std::vector<uint8_t> read_frame(int timeout_ms = 2000) = 0;
  virtual void close() = 0;
};

// 打开真实串口 (e.g. /dev/ttyUSB0) — 57600 8N1 默认
std::unique_ptr<UartIo> open_serial(const std::string& device, int baud = 57600);

// PTY master fd 包装 (测试用, pair[0] = master fd 我们读写, pair[1] = slave fd 模拟 ZW101)
struct PtyPair { int master_fd; int slave_fd; };
std::unique_ptr<UartIo> open_pty_master(PtyPair pair);

}  // namespace auth

#endif  // AUTH__ZW101_UART_HPP_
