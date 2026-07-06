// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// Zw101Driver frame build 单元测试
#include <gtest/gtest.h>
#include <fcntl.h>
#include <pty.h>
#include <unistd.h>
#include <cstring>

#include "auth/zw101_driver.hpp"
#include "auth/zw101_uart.hpp"

using auth::Zw101Driver;

TEST(Zw101DriverFrame, BuildHandshakeFrame) {
  // PS_HandShake 指令码 0x35, 无参数, 默认地址 0xFFFFFFFF
  // 长度 = 1 (cmd) + 0 (params) + 2 (sum) = 3 = 0x0003
  // sum = pid(0x01) + len_hi(0x00) + len_lo(0x03) + cmd(0x35) = 0x39
  //   high byte = 0x00, low byte = 0x39
  const auto frame = Zw101Driver::build_cmd_frame(0xFFFFFFFF, 0x35, {});
  ASSERT_EQ(frame.size(), 12u);
  EXPECT_EQ(frame[0], 0xEF);
  EXPECT_EQ(frame[1], 0x01);
  EXPECT_EQ(frame[2], 0xFF);
  EXPECT_EQ(frame[3], 0xFF);
  EXPECT_EQ(frame[4], 0xFF);
  EXPECT_EQ(frame[5], 0xFF);
  EXPECT_EQ(frame[6], 0x01);
  EXPECT_EQ(frame[7], 0x00);
  EXPECT_EQ(frame[8], 0x03);
  EXPECT_EQ(frame[9], 0x35);
  EXPECT_EQ(frame[10], 0x00);
  EXPECT_EQ(frame[11], 0x39);
}

TEST(Zw101DriverFrame, BuildGenCharFrame) {
  // PS_GenChar (0x02), BufferID=1, 地址 0xFFFFFFFF
  // 长度 = 1 (cmd) + 1 (BufferID) + 2 (sum) = 4 = 0x0004
  // sum = 0x01 + 0x00 + 0x04 + 0x02 + 0x01 = 0x08
  const auto frame = Zw101Driver::build_cmd_frame(0xFFFFFFFF, 0x02, {0x01});
  ASSERT_EQ(frame.size(), 13u);  // 12 + 1 param byte
  EXPECT_EQ(frame[6], 0x01);
  EXPECT_EQ(frame[7], 0x00);
  EXPECT_EQ(frame[8], 0x04);
  EXPECT_EQ(frame[9], 0x02);
  EXPECT_EQ(frame[10], 0x01);
  EXPECT_EQ(frame[11], 0x00);
  EXPECT_EQ(frame[12], 0x08);
}

TEST(Zw101DriverFrame, BuildWithCustomAddress) {
  // 地址 0xAABBCCDD, PS_HandShake
  const auto frame = Zw101Driver::build_cmd_frame(0xAABBCCDD, 0x35, {});
  EXPECT_EQ(frame[2], 0xAA);
  EXPECT_EQ(frame[3], 0xBB);
  EXPECT_EQ(frame[4], 0xCC);
  EXPECT_EQ(frame[5], 0xDD);
  // sum = 0x01 + 0x00 + 0x03 + 0x35 = 0x39 (与 0xFFFFFFFF 同)
  EXPECT_EQ(frame[10], 0x00);
  EXPECT_EQ(frame[11], 0x39);
}

// ---- parse_response tests (Task 2) ----

TEST(Zw101DriverParse, ParseNoFingerResponse) {
  // PS_GetImage 响应: 无手指
  // EF 01 FF FF FF FF 07 00 03 02 00 07
  const std::vector<uint8_t> raw = {
    0xEF, 0x01, 0xFF, 0xFF, 0xFF, 0xFF,
    0x07, 0x00, 0x03,
    0x02,                                        // confirm = NO_FINGER
    0x00, 0x07                                   // sum
  };
  const auto resp = Zw101Driver::parse_response(raw);
  EXPECT_EQ(resp.status, Zw101Driver::Status::NO_FINGER);
  EXPECT_TRUE(resp.data.empty());
}

TEST(Zw101DriverParse, ParseOkResponse) {
  // PS_GetImage 响应: 成功 (无 data)
  const std::vector<uint8_t> raw = {
    0xEF, 0x01, 0xFF, 0xFF, 0xFF, 0xFF,
    0x07, 0x00, 0x03, 0x00, 0x00, 0x05
  };
  const auto resp = Zw101Driver::parse_response(raw);
  EXPECT_EQ(resp.status, Zw101Driver::Status::OK);
  EXPECT_TRUE(resp.data.empty());
}

TEST(Zw101DriverParse, ParseValidTemplateNumResponse) {
  // PS_ValidTempleteNum (0x1D) 响应: confirm=00, ValidN=2 bytes
  // 假设 ValidN=0x000A (10)
  const std::vector<uint8_t> raw = {
    0xEF, 0x01, 0xFF, 0xFF, 0xFF, 0xFF,
    0x07, 0x00, 0x05, 0x00,
    0x00, 0x0A,                                        // ValidN
    0x00, 0x10                                          // sum
  };
  const auto resp = Zw101Driver::parse_response(raw);
  EXPECT_EQ(resp.status, Zw101Driver::Status::OK);
  ASSERT_EQ(resp.data.size(), 2u);
  EXPECT_EQ(resp.data[0], 0x00);
  EXPECT_EQ(resp.data[1], 0x0A);
}

TEST(Zw101DriverParse, RejectTooShortFrame) {
  const std::vector<uint8_t> raw = {0xEF, 0x01};
  EXPECT_THROW(Zw101Driver::parse_response(raw), std::invalid_argument);
}

TEST(Zw101DriverParse, RejectBadHeader) {
  const std::vector<uint8_t> raw = {
    0xAA, 0x01, 0xFF, 0xFF, 0xFF, 0xFF,
    0x07, 0x00, 0x03, 0x00, 0x00, 0x05
  };
  EXPECT_THROW(Zw101Driver::parse_response(raw), std::invalid_argument);
}

// ---- UartIo PTY 集成测试 (Task 3) ----

TEST(UartIoPty, OpenAndWriteRead) {
  int master = -1, slave = -1;
  ASSERT_EQ(openpty(&master, &slave, nullptr, nullptr), 0) << strerror(errno);
  // 把字节写到 master, 从 slave 读
  const char c = 'X';
  ASSERT_EQ(write(master, &c, 1), 1);
  char got = 0;
  ASSERT_EQ(read(slave, &got, 1), 1);
  EXPECT_EQ(got, 'X');
  close(master);
  close(slave);
}

TEST(UartIoPty, WriteReadFrameFullCycle) {
  int master = -1, slave = -1;
  ASSERT_EQ(openpty(&master, &slave, nullptr, nullptr), 0);
  auth::PtyPair pair{master, slave};
  auto uart = auth::open_pty_master(pair);
  ASSERT_NE(uart, nullptr);

  const std::vector<uint8_t> sent{0xEF, 0x01, 0xAA, 0xBB, 0xCC, 0xDD,
                                    0x07, 0x00, 0x03, 0x55, 0x00, 0x60};
  EXPECT_TRUE(uart->write(sent));
  // 模拟 ZW101 在 slave 写应答, master 读
  ASSERT_EQ(write(slave, sent.data(), sent.size()),
            static_cast<ssize_t>(sent.size()));

  const auto received = uart->read_frame(500);
  EXPECT_EQ(received, sent);
}

// ---- Zw101Driver 业务命令 + handshake (Task 4) ----

namespace {
class MockUartIo : public auth::UartIo {
 public:
  std::vector<std::vector<uint8_t>> written;
  std::vector<uint8_t> scripted_reply;
  bool write(const std::vector<uint8_t>& data) override {
    written.push_back(data);
    return true;
  }
  std::vector<uint8_t> read_frame(int /*timeout_ms*/) override { return scripted_reply; }
  void close() override {}
};
}  // namespace

TEST(Zw101DriverCmd, HandshakeSendsCorrectFrame) {
  auto mock = std::make_unique<MockUartIo>();
  auto* raw_mock = mock.get();
  // HandShake 应答: confirm=0x55 表示设备正常
  raw_mock->scripted_reply = {0xEF, 0x01, 0xFF, 0xFF, 0xFF, 0xFF,
                              0x07, 0x00, 0x03, 0x55,
                              0x00, 0x60};
  Zw101Driver drv;
  ASSERT_TRUE(drv.open(std::move(mock), 0xFFFFFFFF));
  EXPECT_EQ(drv.handshake(), Zw101Driver::Status::OK);
  ASSERT_EQ(raw_mock->written.size(), 1u);
  // 验证发的帧是 HandShake (cmd 0x35, addr FFFFFFFF, no params)
  EXPECT_EQ(raw_mock->written[0][9], 0x35);
}

TEST(Zw101DriverCmd, GetImageReturnsNoFinger) {
  auto mock = std::make_unique<MockUartIo>();
  auto* raw_mock = mock.get();
  raw_mock->scripted_reply = {0xEF, 0x01, 0xFF, 0xFF, 0xFF, 0xFF,
                              0x07, 0x00, 0x03, 0x02, 0x00, 0x07};
  Zw101Driver drv;
  drv.open(std::move(mock), 0xFFFFFFFF);
  EXPECT_EQ(drv.getImage(), Zw101Driver::Status::NO_FINGER);
  ASSERT_EQ(raw_mock->written[0][9], 0x01);  // cmd = 0x01
}

TEST(Zw101DriverCmd, StoreCharPageIdEncoding) {
  auto mock = std::make_unique<MockUartIo>();
  auto* raw_mock = mock.get();
  raw_mock->scripted_reply = {0xEF, 0x01, 0xFF, 0xFF, 0xFF, 0xFF,
                              0x07, 0x00, 0x03, 0x00, 0x00, 0x05};
  Zw101Driver drv;
  drv.open(std::move(mock), 0xFFFFFFFF);
  EXPECT_EQ(drv.storeChar(1, 0x000A), Zw101Driver::Status::OK);
  // params: BufferID=1, PageID=0x000A (BE: 00 0A)
  ASSERT_GE(raw_mock->written[0].size(), 13u);
  EXPECT_EQ(raw_mock->written[0][9], 0x06);   // cmd
  EXPECT_EQ(raw_mock->written[0][10], 0x01);  // BufferID
  EXPECT_EQ(raw_mock->written[0][11], 0x00);  // PageID hi
  EXPECT_EQ(raw_mock->written[0][12], 0x0A);  // PageID lo
}
