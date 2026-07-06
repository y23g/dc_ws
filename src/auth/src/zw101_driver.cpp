// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// Zw101Driver 业务方法实现 (Task 4)
#include "auth/zw101_driver.hpp"

#include <cstring>
#include <vector>

namespace auth {

bool Zw101Driver::open(std::unique_ptr<UartIo> uart, uint32_t addr) {
  if (!uart) return false;
  uart_ = std::move(uart);
  addr_ = addr;
  return true;
}

void Zw101Driver::close() {
  if (uart_) uart_->close();
  uart_.reset();
}

Zw101Driver::Status Zw101Driver::exchange_cmd(
    uint8_t cmd, const std::vector<uint8_t>& params,
    std::vector<uint8_t>* response, int timeout_ms) {
  if (!uart_) return Status::OTHER;
  const auto frame = build_cmd_frame(addr_, cmd, params);
  if (!uart_->write(frame)) return Status::RECV_ERR;
  *response = uart_->read_frame(timeout_ms);
  if (response->size() < 12) return Status::TIMEOUT;
  return Status::OK;
}

Zw101Driver::Status Zw101Driver::handshake() {
  std::vector<uint8_t> response;
  if (exchange_cmd(0x35, {}, &response) != Status::OK) return Status::OTHER;
  try {
    return parse_response(response).status;
  } catch (...) {
    return Status::RECV_ERR;
  }
}

Zw101Driver::Status Zw101Driver::getImage() {
  std::vector<uint8_t> response;
  if (exchange_cmd(0x01, {}, &response) != Status::OK) return Status::OTHER;
  try { return parse_response(response).status; } catch (...) { return Status::RECV_ERR; }
}

Zw101Driver::Status Zw101Driver::genChar(int buffer_id) {
  std::vector<uint8_t> response;
  if (exchange_cmd(0x02, {static_cast<uint8_t>(buffer_id)}, &response)
      != Status::OK) return Status::OTHER;
  try { return parse_response(response).status; } catch (...) { return Status::RECV_ERR; }
}

Zw101Driver::Status Zw101Driver::regModel() {
  std::vector<uint8_t> response;
  if (exchange_cmd(0x05, {}, &response) != Status::OK) return Status::OTHER;
  try { return parse_response(response).status; } catch (...) { return Status::RECV_ERR; }
}

Zw101Driver::Status Zw101Driver::storeChar(int buffer_id, int page_id) {
  std::vector<uint8_t> response;
  // 参数: BufferID(1) + PageID(2 BE)
  std::vector<uint8_t> params{
    static_cast<uint8_t>(buffer_id),
    static_cast<uint8_t>((page_id >> 8) & 0xFF),
    static_cast<uint8_t>(page_id & 0xFF)
  };
  if (exchange_cmd(0x06, params, &response) != Status::OK) return Status::OTHER;
  try { return parse_response(response).status; } catch (...) { return Status::RECV_ERR; }
}

Zw101Driver::Status Zw101Driver::loadChar(int buffer_id, int page_id) {
  std::vector<uint8_t> response;
  std::vector<uint8_t> params{
    static_cast<uint8_t>(buffer_id),
    static_cast<uint8_t>((page_id >> 8) & 0xFF),
    static_cast<uint8_t>(page_id & 0xFF)
  };
  if (exchange_cmd(0x07, params, &response) != Status::OK) return Status::OTHER;
  try { return parse_response(response).status; } catch (...) { return Status::RECV_ERR; }
}

Zw101Driver::Status Zw101Driver::search(int buffer_id, int start_page,
                                       int page_num, int* matched_page,
                                       int* score) {
  std::vector<uint8_t> response;
  std::vector<uint8_t> params{
    static_cast<uint8_t>(buffer_id),
    static_cast<uint8_t>((start_page >> 8) & 0xFF),
    static_cast<uint8_t>(start_page & 0xFF),
    static_cast<uint8_t>((page_num >> 8) & 0xFF),
    static_cast<uint8_t>(page_num & 0xFF)
  };
  if (exchange_cmd(0x04, params, &response) != Status::OK) return Status::OTHER;
  try {
    const auto resp = parse_response(response);
    if (resp.status != Status::OK) return resp.status;
    if (resp.data.size() >= 4) {
      *matched_page = (resp.data[0] << 8) | resp.data[1];
      *score = (resp.data[2] << 8) | resp.data[3];
    } else {
      *matched_page = 0;
      *score = 0;
    }
    return Status::OK;
  } catch (...) { return Status::RECV_ERR; }
}

Zw101Driver::Status Zw101Driver::deleteChar(int page_id, int n) {
  std::vector<uint8_t> response;
  std::vector<uint8_t> params{
    static_cast<uint8_t>((page_id >> 8) & 0xFF),
    static_cast<uint8_t>(page_id & 0xFF),
    static_cast<uint8_t>((n >> 8) & 0xFF),
    static_cast<uint8_t>(n & 0xFF)
  };
  if (exchange_cmd(0x0C, params, &response) != Status::OK) return Status::OTHER;
  try { return parse_response(response).status; } catch (...) { return Status::RECV_ERR; }
}

int Zw101Driver::validTemplateNum() {
  std::vector<uint8_t> response;
  if (exchange_cmd(0x1D, {}, &response) != Status::OK) return -1;
  try {
    const auto resp = parse_response(response);
    if (resp.status != Status::OK || resp.data.size() < 2) return -1;
    return (resp.data[0] << 8) | resp.data[1];
  } catch (...) { return -1; }
}

}  // namespace auth
