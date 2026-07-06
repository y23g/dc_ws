// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "crypto/rsa.hpp"

#include <openssl/bio.h>
#include <openssl/evp.h>
#include <openssl/pem.h>

#include <memory>

namespace crypto {

namespace {
using BioPtr = std::unique_ptr<BIO, decltype(&BIO_free)>;
using PkeyPtr = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;
using CtxPtr = std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)>;

PkeyPtr load_private(const std::string& pem) {
  BioPtr bio(BIO_new_mem_buf(pem.data(), static_cast<int>(pem.size())), BIO_free);
  if (!bio) return {nullptr, EVP_PKEY_free};
  return PkeyPtr(PEM_read_bio_PrivateKey(bio.get(), nullptr, nullptr, nullptr),
                 EVP_PKEY_free);
}

PkeyPtr load_public(const std::string& pem) {
  BioPtr bio(BIO_new_mem_buf(pem.data(), static_cast<int>(pem.size())), BIO_free);
  if (!bio) return {nullptr, EVP_PKEY_free};
  return PkeyPtr(PEM_read_bio_PUBKEY(bio.get(), nullptr, nullptr, nullptr),
                 EVP_PKEY_free);
}
}  // namespace

bool rsa_generate(std::string* priv_pem, std::string* pub_pem, int bits) {
  if (!priv_pem || !pub_pem) return false;
  PkeyPtr pkey(EVP_RSA_gen(static_cast<unsigned int>(bits)), EVP_PKEY_free);
  if (!pkey) return false;

  BioPtr priv_bio(BIO_new(BIO_s_mem()), BIO_free);
  BioPtr pub_bio(BIO_new(BIO_s_mem()), BIO_free);
  if (!priv_bio || !pub_bio) return false;
  if (PEM_write_bio_PrivateKey(priv_bio.get(), pkey.get(), nullptr, nullptr, 0,
                               nullptr, nullptr) != 1)
    return false;
  if (PEM_write_bio_PUBKEY(pub_bio.get(), pkey.get()) != 1) return false;

  char* data = nullptr;
  long len = BIO_get_mem_data(priv_bio.get(), &data);
  priv_pem->assign(data, static_cast<size_t>(len));
  len = BIO_get_mem_data(pub_bio.get(), &data);
  pub_pem->assign(data, static_cast<size_t>(len));
  return true;
}

bool rsa_sign(const std::string& priv_pem, const uint8_t* data, size_t n,
              std::vector<uint8_t>* sig) {
  if (!sig) return false;
  PkeyPtr pkey = load_private(priv_pem);
  if (!pkey) return false;
  CtxPtr ctx(EVP_MD_CTX_new(), EVP_MD_CTX_free);
  if (!ctx) return false;
  if (EVP_DigestSignInit(ctx.get(), nullptr, EVP_sha256(), nullptr, pkey.get()) != 1)
    return false;
  size_t sig_len = 0;
  if (EVP_DigestSign(ctx.get(), nullptr, &sig_len, data, n) != 1) return false;
  sig->resize(sig_len);
  if (EVP_DigestSign(ctx.get(), sig->data(), &sig_len, data, n) != 1) return false;
  sig->resize(sig_len);
  return true;
}

bool rsa_verify(const std::string& pub_pem, const uint8_t* data, size_t n,
                const uint8_t* sig, size_t sig_n) {
  PkeyPtr pkey = load_public(pub_pem);
  if (!pkey) return false;
  CtxPtr ctx(EVP_MD_CTX_new(), EVP_MD_CTX_free);
  if (!ctx) return false;
  if (EVP_DigestVerifyInit(ctx.get(), nullptr, EVP_sha256(), nullptr, pkey.get()) != 1)
    return false;
  return EVP_DigestVerify(ctx.get(), sig, sig_n, data, n) == 1;
}

}  // namespace crypto
