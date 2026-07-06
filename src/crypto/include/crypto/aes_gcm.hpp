// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// AES-256-GCM 认证加密 (S07, IF-23 HTTPS/静态加密基础)。
#ifndef CRYPTO__AES_GCM_HPP_
#define CRYPTO__AES_GCM_HPP_

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace crypto {

constexpr size_t kKeyBytes = 32;  // 256-bit
constexpr size_t kIvBytes = 12;   // 96-bit GCM nonce
constexpr size_t kTagBytes = 16;  // 128-bit auth tag

using Key = std::array<uint8_t, kKeyBytes>;
using Iv = std::array<uint8_t, kIvBytes>;
using Tag = std::array<uint8_t, kTagBytes>;

/// 一个加密块: IV(随密文) + 密文 + 认证标签。
struct EncryptedBlob {
  Iv iv{};
  std::vector<uint8_t> ciphertext;
  Tag tag{};
};

class AesGcmCipher {
 public:
  explicit AesGcmCipher(const Key& key) : key_(key) {}

  /// 加密; 每次生成随机 IV。aad 为附加认证数据(可空)。
  EncryptedBlob encrypt(const uint8_t* plaintext, size_t n,
                        const uint8_t* aad = nullptr, size_t aad_n = 0) const;

  /// 解密并校验标签; 认证失败返回 false 且 out 不可信。
  bool decrypt(const EncryptedBlob& blob, std::vector<uint8_t>* out,
               const uint8_t* aad = nullptr, size_t aad_n = 0) const;

  static Key random_key();
  static Iv random_iv();

 private:
  Key key_;
};

}  // namespace crypto

#endif  // CRYPTO__AES_GCM_HPP_
