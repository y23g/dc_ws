// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// RSA-2048 签名/验签 (S10 OTA 包签名)。
#ifndef CRYPTO__RSA_HPP_
#define CRYPTO__RSA_HPP_

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace crypto {

/// 生成 RSA 密钥对 (PEM)。仅工具/测试用。
bool rsa_generate(std::string* priv_pem, std::string* pub_pem, int bits = 2048);

/// 用私钥对 data 做 SHA256-with-RSA 签名。
bool rsa_sign(const std::string& priv_pem, const uint8_t* data, size_t n,
              std::vector<uint8_t>* sig);

/// 用公钥验签; 通过返回 true。
bool rsa_verify(const std::string& pub_pem, const uint8_t* data, size_t n,
                const uint8_t* sig, size_t sig_n);

}  // namespace crypto

#endif  // CRYPTO__RSA_HPP_
