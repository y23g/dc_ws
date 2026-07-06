// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// LinuxUartIo: termios 实现
#include "auth/zw101_uart.hpp"

#include <cerrno>
#include <chrono>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <termios.h>
#include <unistd.h>

namespace auth {

class LinuxUartIo : public UartIo {
 public:
  explicit LinuxUartIo(int fd) : fd_(fd) {}
  ~LinuxUartIo() override { close(); }

  bool write(const std::vector<uint8_t>& data) override {
    size_t total = 0;
    while (total < data.size()) {
      ssize_t n = ::write(fd_, data.data() + total, data.size() - total);
      if (n <= 0) return false;
      total += n;
    }
    return true;
  }

  std::vector<uint8_t> read_frame(int timeout_ms = 2000) override {
    std::vector<uint8_t> buf;
    if (fd_ < 0) return buf;
    struct pollfd pfd = {fd_, POLLIN, 0};
    const auto deadline = std::chrono::steady_clock::now() +
                           std::chrono::milliseconds(timeout_ms);
    while (std::chrono::steady_clock::now() < deadline) {
      int remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
          deadline - std::chrono::steady_clock::now()).count();
      if (remaining <= 0) break;
      int ret = ::poll(&pfd, 1, remaining);
      if (ret <= 0) break;
      uint8_t chunk[256];
      ssize_t n = ::read(fd_, chunk, sizeof(chunk));
      if (n <= 0) break;
      buf.insert(buf.end(), chunk, chunk + n);
    }
    return buf;
  }

  void close() override {
    if (fd_ >= 0) { ::close(fd_); fd_ = -1; }
  }

 private:
  int fd_ = -1;
};

static speed_t baud_to_constant(int baud) {
  switch (baud) {
    case 9600: return B9600;
    case 19200: return B19200;
    case 38400: return B38400;
    case 57600: return B57600;
    case 115200: return B115200;
    default: return B0;
  }
}

std::unique_ptr<UartIo> open_serial(const std::string& device, int baud) {
  int fd = ::open(device.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
  if (fd < 0) return nullptr;
  struct termios tio;
  if (tcgetattr(fd, &tio) != 0) { ::close(fd); return nullptr; }
  cfmakeraw(&tio);
  tio.c_cflag |= (CREAD | CLOCAL);
  tio.c_cflag &= ~CSTOPB;
  tio.c_cflag &= ~PARENB;
  tio.c_cflag &= ~CSIZE;
  tio.c_cflag |= CS8;
  tio.c_cc[VMIN] = 0;
  tio.c_cc[VTIME] = 10;
  cfsetspeed(&tio, baud_to_constant(baud));
  if (tcsetattr(fd, TCSANOW, &tio) != 0) { ::close(fd); return nullptr; }
  return std::make_unique<LinuxUartIo>(fd);
}

std::unique_ptr<UartIo> open_pty_master(PtyPair pair) {
  return std::make_unique<LinuxUartIo>(pair.master_fd);
}

}  // namespace auth
