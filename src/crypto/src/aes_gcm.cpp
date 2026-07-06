// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "crypto/aes_gcm.hpp"

#include <openssl/evp.h>
#include <openssl/rand.h>

#include <memory>

namespace crypto {

namespace {
using CtxPtr = std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)>;
CtxPtr make_ctx() { return CtxPtr(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free); }
}  // namespace

Key AesGcmCipher::random_key() {
  Key k{};
  RAND_bytes(k.data(), static_cast<int>(k.size()));
  return k;
}

Iv AesGcmCipher::random_iv() {
  Iv iv{};
  RAND_bytes(iv.data(), static_cast<int>(iv.size()));
  return iv;
}

EncryptedBlob AesGcmCipher::encrypt(const uint8_t* plaintext, size_t n,
                                    const uint8_t* aad, size_t aad_n) const {
  EncryptedBlob blob;
  blob.iv = random_iv();
  blob.ciphertext.resize(n);

  auto ctx = make_ctx();
  if (!ctx) return blob;

  int len = 0;
  EVP_EncryptInit_ex(ctx.get(), EVP_aes_256_gcm(), nullptr, nullptr, nullptr);
  EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_SET_IVLEN, kIvBytes, nullptr);
  EVP_EncryptInit_ex(ctx.get(), nullptr, nullptr, key_.data(), blob.iv.data());

  if (aad && aad_n > 0) {
    EVP_EncryptUpdate(ctx.get(), nullptr, &len, aad, static_cast<int>(aad_n));
  }
  if (n > 0) {
    EVP_EncryptUpdate(ctx.get(), blob.ciphertext.data(), &len, plaintext,
                      static_cast<int>(n));
  }
  int final_len = 0;
  EVP_EncryptFinal_ex(ctx.get(), blob.ciphertext.data() + len, &final_len);
  EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_GET_TAG, kTagBytes,
                      blob.tag.data());
  return blob;
}

bool AesGcmCipher::decrypt(const EncryptedBlob& blob, std::vector<uint8_t>* out,
                           const uint8_t* aad, size_t aad_n) const {
  if (out == nullptr) return false;
  out->resize(blob.ciphertext.size());

  auto ctx = make_ctx();
  if (!ctx) return false;

  int len = 0;
  EVP_DecryptInit_ex(ctx.get(), EVP_aes_256_gcm(), nullptr, nullptr, nullptr);
  EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_SET_IVLEN, kIvBytes, nullptr);
  EVP_DecryptInit_ex(ctx.get(), nullptr, nullptr, key_.data(), blob.iv.data());

  if (aad && aad_n > 0) {
    EVP_DecryptUpdate(ctx.get(), nullptr, &len, aad, static_cast<int>(aad_n));
  }
  if (!blob.ciphertext.empty()) {
    EVP_DecryptUpdate(ctx.get(), out->data(), &len, blob.ciphertext.data(),
                      static_cast<int>(blob.ciphertext.size()));
  }
  // 设置期望标签, Final 校验。
  Tag tag = blob.tag;
  EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_SET_TAG, kTagBytes, tag.data());
  int final_len = 0;
  const int ok = EVP_DecryptFinal_ex(ctx.get(), out->data() + len, &final_len);
  if (ok <= 0) {
    out->clear();
    return false;  // 认证失败 (篡改/错误密钥/AAD 不符)
  }
  return true;
}

}  // namespace crypto
