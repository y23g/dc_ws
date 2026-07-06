// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 十六进制编解码 (S07 辅助)。
#ifndef CRYPTO__HEX_HPP_
#define CRYPTO__HEX_HPP_

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace crypto {

std::string to_hex(const uint8_t* data, size_t n);
std::string to_hex(const std::vector<uint8_t>& data);

/// 解析 hex 字符串; 非法字符或奇数长度返回 false。
bool from_hex(const std::string& hex, std::vector<uint8_t>* out);

}  // namespace crypto

#endif  // CRYPTO__HEX_HPP_
