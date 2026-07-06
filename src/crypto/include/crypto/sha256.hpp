// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// SHA-256 摘要 (S07/S09: 分片与整文件完整性校验 IF-25/IF-27)。
#ifndef CRYPTO__SHA256_HPP_
#define CRYPTO__SHA256_HPP_

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace crypto {

std::array<uint8_t, 32> sha256(const uint8_t* data, size_t n);
std::string sha256_hex(const uint8_t* data, size_t n);

/// 流式计算文件 SHA-256 (大文件不全载入内存); 失败返回空串。
std::string sha256_file_hex(const std::string& path);

}  // namespace crypto

#endif  // CRYPTO__SHA256_HPP_
