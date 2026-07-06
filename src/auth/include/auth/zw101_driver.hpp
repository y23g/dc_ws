// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// ZW101 半导体指纹模组驱动 (frame 协议层 + termios 收发)。
// 协议参考: ZW101 半导体指纹模组规格书 V1.2 + 用户手册 V1.5.1
//
// 帧格式 (命令包, PID=0x01):
//   0xEF 0x01 | addr(4 bytes BE) | 0x01 | len(2 BE) | cmd(1) | params(N) | sum(2 BE)
//   len = 1 (cmd) + params.size() + 2 (sum 自身占 2 字节)
//   sum = (pid + len_hi + len_lo + cmd + params[0..N]) & 0xFFFF
//
// 帧格式 (应答包, PID=0x07):
//   0xEF 0x01 | addr(4) | 0x07 | len(2) | confirm(1) | data(len-3) | sum(2)
//   confirm 第 1 字节: 错误码; data 是返回参数 (确认字之后)
#ifndef AUTH__ZW101_DRIVER_HPP_
#define AUTH__ZW101_DRIVER_HPP_

#include <cstdint>
#include <stdexcept>
#include <vector>

namespace auth {

class Zw101Driver {
 public:
  // 错误码 (来自 ZW101 手册)
  enum class Status : uint8_t {
    OK = 0x00, RECV_ERR = 0x01, NO_FINGER = 0x02, IMAGE_FAIL = 0x03,
    IMAGE_DRY = 0x04, IMAGE_WET = 0x05, IMAGE_MESSY = 0x06, FEW_POINTS = 0x07,
    NO_MATCH = 0x08, NOT_FOUND = 0x09, MERGE_FAIL = 0x0A, OVER_RANGE = 0x0B,
    READ_ERR = 0x0C, UP_FAIL = 0x0D, DOWN_FAIL = 0x0F, DELETE_FAIL = 0x10,
    EMPTY_FAIL = 0x11, NOT_EMPTY = 0x22, EMPTY = 0x23, ENROLL_TIMES = 0x25,
    TIMEOUT = 0x26, EXIST = 0x27, RELATE = 0x28, INIT_FAIL = 0x29, OTHER = 0xFF
  };

  // 构建命令帧 (Testable, 不依赖硬件)
  static std::vector<uint8_t> build_cmd_frame(
      uint32_t addr, uint8_t cmd, const std::vector<uint8_t>& params);

  // 校验和计算 (Testable, 不依赖硬件)
  static uint16_t calc_checksum(const std::vector<uint8_t>& payload);

  // 解析应答包 (Testable, 不依赖硬件)
  struct Response {
    Status status;
    std::vector<uint8_t> data;  // 确认字之后的数据
  };
  static Response parse_response(const std::vector<uint8_t>& raw);

  // 打开 / 关闭 + 业务命令 (Task 4, 实现见 .cpp)
  bool open(std::unique_ptr<UartIo> uart, uint32_t addr);
  void close();
  Status handshake();
  Status getImage();
  Status genChar(int buffer_id = 1);
  Status regModel();
  Status storeChar(int buffer_id = 1, int page_id = 1);
  Status loadChar(int buffer_id = 1, int page_id = 1);
  Status search(int buffer_id, int start_page, int page_num,
                int* matched_page, int* score);
  Status deleteChar(int page_id, int n = 1);
  int validTemplateNum();

 private:
  Status exchange_cmd(uint8_t cmd, const std::vector<uint8_t>& params,
                      std::vector<uint8_t>* response, int timeout_ms = 2000);
  std::unique_ptr<UartIo> uart_;
  uint32_t addr_ = 0xFFFFFFFF;
};

// ---- inline implementations (header-only, no .cpp yet) ----

inline uint16_t Zw101Driver::calc_checksum(const std::vector<uint8_t>& payload) {
  uint32_t sum = 0;
  for (uint8_t b : payload) sum += b;
  return static_cast<uint16_t>(sum & 0xFFFF);
}

inline std::vector<uint8_t> Zw101Driver::build_cmd_frame(
    uint32_t addr, uint8_t cmd, const std::vector<uint8_t>& params) {
  std::vector<uint8_t> frame;
  frame.reserve(8 + params.size());
  frame.push_back(0xEF);
  frame.push_back(0x01);
  frame.push_back(static_cast<uint8_t>((addr >> 24) & 0xFF));
  frame.push_back(static_cast<uint8_t>((addr >> 16) & 0xFF));
  frame.push_back(static_cast<uint8_t>((addr >> 8) & 0xFF));
  frame.push_back(static_cast<uint8_t>(addr & 0xFF));
  frame.push_back(0x01);  // PID = command
  const uint16_t len = static_cast<uint16_t>(1 + params.size() + 2);
  frame.push_back(static_cast<uint8_t>((len >> 8) & 0xFF));
  frame.push_back(static_cast<uint8_t>(len & 0xFF));
  frame.push_back(cmd);
  for (uint8_t p : params) frame.push_back(p);
  // sum payload = PID + len + cmd + params
  std::vector<uint8_t> sum_payload;
  sum_payload.reserve(3 + params.size());
  sum_payload.push_back(0x01);
  sum_payload.push_back(static_cast<uint8_t>((len >> 8) & 0xFF));
  sum_payload.push_back(static_cast<uint8_t>(len & 0xFF));
  sum_payload.push_back(cmd);
  for (uint8_t p : params) sum_payload.push_back(p);
  const uint16_t sum = calc_checksum(sum_payload);
  frame.push_back(static_cast<uint8_t>((sum >> 8) & 0xFF));
  frame.push_back(static_cast<uint8_t>(sum & 0xFF));
  return frame;
}

inline Zw101Driver::Response Zw101Driver::parse_response(
    const std::vector<uint8_t>& raw) {
  if (raw.size() < 12) {
    throw std::invalid_argument("ZW101 response too short");
  }
  if (raw[0] != 0xEF || raw[1] != 0x01) {
    throw std::invalid_argument("ZW101 response bad header");
  }
  if (raw[6] != 0x07) {
    throw std::invalid_argument("ZW101 response not an ACK packet");
  }
  Response resp;
  resp.status = static_cast<Status>(raw[9]);
  const uint16_t len = (static_cast<uint16_t>(raw[7]) << 8) | raw[8];
  // data 长度 = len - 3 (1 byte confirm + 2 bytes sum)
  if (len > 3 && raw.size() >= 9 + 1 + (len - 3)) {
    resp.data.assign(raw.begin() + 10, raw.begin() + 10 + (len - 3));
  }
  return resp;
}

}  // namespace auth

#endif  // AUTH__ZW101_DRIVER_HPP_
