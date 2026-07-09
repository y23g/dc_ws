// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "edge_agent_transport_http/cert_manager.hpp"

#include <sys/stat.h>
#include <sys/types.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <openssl/bio.h>
#include <openssl/bn.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rsa.h>
#include <openssl/x509.h>
#include <openssl/x509_vfy.h>

namespace edge_agent_transport_http {

namespace {
namespace fs = std::filesystem;

// 把 OpenSSL 错误栈拼成单行字符串，方便上层打日志。
std::string openssl_error(const char* ctx) {
  char buf[256];
  unsigned long e = ERR_get_error();
  std::ostringstream oss;
  oss << ctx;
  if (e != 0) {
    ERR_error_string_n(e, buf, sizeof(buf));
    oss << ": " << buf;
  } else {
    oss << ": (no error)";
  }
  return oss.str();
}

// 把 BIO* 里的 PEM 数据读到 std::string。
std::string bio_to_string(BIO* bio) {
  if (!bio) return {};
  char* data = nullptr;
  long n = BIO_get_mem_data(bio, &data);
  if (n <= 0 || data == nullptr) return {};
  return std::string(data, static_cast<size_t>(n));
}

// chmod 0600（仅在非 Windows 上设置；Windows 跳过）。
void chmod_0600(const std::string& path) {
#if defined(_WIN32)
  (void)path;  // Windows 上没有 POSIX 权限位，NOP
#else
  ::chmod(path.c_str(), S_IRUSR | S_IWUSR);  // 0600
#endif
}

void ensure_parent_dir(const std::string& path) {
  if (path.empty()) return;
  const fs::path parent = fs::path(path).parent_path();
  if (!parent.empty()) {
    fs::create_directories(parent);
  }
}

}  // namespace

CertManager::CertManager() = default;

void CertManager::set_paths(const std::string& cert, const std::string& key) {
  cert_path_ = cert;
  key_path_ = key;
}

void CertManager::set_device_sn(const std::string& sn) {
  if (!sn.empty()) {
    device_sn_ = sn;
  }
}

std::string CertManager::ensure_private_key() {
  // 1) key_path 已存在 → 解析公钥 PEM 直接返回
  if (!key_path_.empty()) {
    std::ifstream kf(key_path_);
    if (kf.good()) {
      // 用 BIO 重新读一遍，保证 PEM 真的能解析
      BIO* kb = BIO_new_file(key_path_.c_str(), "r");
      if (kb) {
        EVP_PKEY* pkey = PEM_read_bio_PrivateKey(kb, nullptr, nullptr, nullptr);
        BIO_free(kb);
        if (pkey) {
          BIO* pb = BIO_new(BIO_s_mem());
          if (pb) {
            if (PEM_write_bio_PUBKEY(pb, pkey) == 1) {
              std::string pub_pem = bio_to_string(pb);
              BIO_free(pb);
              EVP_PKEY_free(pkey);
              return pub_pem;
            }
            BIO_free(pb);
          }
          EVP_PKEY_free(pkey);
        }
      }
    }
  }

  // 2) 否则生成新的 RSA-2048 私钥
  EVP_PKEY* pkey = EVP_PKEY_new();
  if (!pkey) {
    throw std::runtime_error(openssl_error("EVP_PKEY_new failed"));
  }
  EVP_PKEY_CTX* ctx = EVP_PKEY_CTX_new_id(EVP_PKEY_RSA, nullptr);
  if (!ctx) {
    EVP_PKEY_free(pkey);
    throw std::runtime_error(openssl_error("EVP_PKEY_CTX_new_id failed"));
  }
  if (EVP_PKEY_keygen_init(ctx) <= 0) {
    EVP_PKEY_CTX_free(ctx);
    EVP_PKEY_free(pkey);
    throw std::runtime_error(openssl_error("EVP_PKEY_keygen_init failed"));
  }
  if (EVP_PKEY_CTX_set_rsa_keygen_bits(ctx, 2048) <= 0) {
    EVP_PKEY_CTX_free(ctx);
    EVP_PKEY_free(pkey);
    throw std::runtime_error(openssl_error("set_rsa_keygen_bits failed"));
  }
  if (EVP_PKEY_keygen(ctx, &pkey) <= 0) {
    EVP_PKEY_CTX_free(ctx);
    EVP_PKEY_free(pkey);
    throw std::runtime_error(openssl_error("EVP_PKEY_keygen failed"));
  }
  EVP_PKEY_CTX_free(ctx);

  // 3) 写到 key_path_，chmod 0600
  if (key_path_.empty()) {
    EVP_PKEY_free(pkey);
    throw std::runtime_error("CertManager: key_path_ not set");
  }
  ensure_parent_dir(key_path_);
  BIO* kb = BIO_new_file(key_path_.c_str(), "w");
  if (!kb) {
    EVP_PKEY_free(pkey);
    throw std::runtime_error(openssl_error("BIO_new_file for private key failed"));
  }
  // 不加密落盘（板上 TEE / 文件系统权限保护）
  if (PEM_write_bio_PrivateKey(kb, pkey, nullptr, nullptr, 0, nullptr, nullptr) != 1) {
    BIO_free(kb);
    EVP_PKEY_free(pkey);
    throw std::runtime_error(openssl_error("PEM_write_bio_PrivateKey failed"));
  }
  BIO_free(kb);
  chmod_0600(key_path_);

  // 4) 导出公钥 PEM 返回
  BIO* pb = BIO_new(BIO_s_mem());
  if (!pb) {
    EVP_PKEY_free(pkey);
    throw std::runtime_error(openssl_error("BIO_new for pubkey failed"));
  }
  if (PEM_write_bio_PUBKEY(pb, pkey) != 1) {
    BIO_free(pb);
    EVP_PKEY_free(pkey);
    throw std::runtime_error(openssl_error("PEM_write_bio_PUBKEY failed"));
  }
  std::string pub_pem = bio_to_string(pb);
  BIO_free(pb);
  EVP_PKEY_free(pkey);
  return pub_pem;
}

std::string CertManager::generate_csr() const {
  if (key_path_.empty()) {
    throw std::runtime_error("CertManager: key_path_ not set");
  }

  // 1) 读私钥
  EVP_PKEY* pkey = nullptr;
  BIO* kb = BIO_new_file(key_path_.c_str(), "r");
  if (!kb) {
    throw std::runtime_error(openssl_error("open key file for CSR failed"));
  }
  pkey = PEM_read_bio_PrivateKey(kb, nullptr, nullptr, nullptr);
  BIO_free(kb);
  if (!pkey) {
    throw std::runtime_error(openssl_error("PEM_read_bio_PrivateKey failed"));
  }

  // 2) 构造 X509_REQ
  X509_REQ* req = X509_REQ_new();
  if (!req) {
    EVP_PKEY_free(pkey);
    throw std::runtime_error(openssl_error("X509_REQ_new failed"));
  }

  // version 0 → X.509 v1 (CSR 标准做法)
  if (X509_REQ_set_version(req, 0) != 1) {
    X509_REQ_free(req);
    EVP_PKEY_free(pkey);
    throw std::runtime_error(openssl_error("X509_REQ_set_version failed"));
  }

  // subject = /CN=<device_sn>
  X509_NAME* name = X509_NAME_new();
  if (!name) {
    X509_REQ_free(req);
    EVP_PKEY_free(pkey);
    throw std::runtime_error(openssl_error("X509_NAME_new failed"));
  }
  // 字段索引 -1 表示按 NID 自动建表
  if (X509_NAME_add_entry_by_txt(
          name, "CN", MBSTRING_ASC,
          reinterpret_cast<const unsigned char*>(device_sn_.c_str()),
          static_cast<int>(device_sn_.size()), -1, 0) != 1) {
    X509_NAME_free(name);
    X509_REQ_free(req);
    EVP_PKEY_free(pkey);
    throw std::runtime_error(openssl_error("X509_NAME_add_entry_by_txt CN failed"));
  }
  if (X509_REQ_set_subject_name(req, name) != 1) {
    X509_NAME_free(name);
    X509_REQ_free(req);
    EVP_PKEY_free(pkey);
    throw std::runtime_error(openssl_error("X509_REQ_set_subject_name failed"));
  }
  X509_NAME_free(name);

  // 3) 设公钥
  if (X509_REQ_set_pubkey(req, pkey) != 1) {
    X509_REQ_free(req);
    EVP_PKEY_free(pkey);
    throw std::runtime_error(openssl_error("X509_REQ_set_pubkey failed"));
  }

  // 4) 用 SHA256 签名
  if (X509_REQ_sign(req, pkey, EVP_sha256()) <= 0) {
    X509_REQ_free(req);
    EVP_PKEY_free(pkey);
    throw std::runtime_error(openssl_error("X509_REQ_sign failed"));
  }

  // 5) 输出 PEM
  BIO* ob = BIO_new(BIO_s_mem());
  if (!ob) {
    X509_REQ_free(req);
    EVP_PKEY_free(pkey);
    throw std::runtime_error(openssl_error("BIO_new for CSR PEM failed"));
  }
  if (PEM_write_bio_X509_REQ(ob, req) != 1) {
    BIO_free(ob);
    X509_REQ_free(req);
    EVP_PKEY_free(pkey);
    throw std::runtime_error(openssl_error("PEM_write_bio_X509_REQ failed"));
  }
  std::string csr_pem = bio_to_string(ob);
  BIO_free(ob);
  X509_REQ_free(req);
  EVP_PKEY_free(pkey);
  return csr_pem;
}

void CertManager::save_cert(const std::string& path, const std::string& pem) {
  const std::string& target = path.empty() ? cert_path_ : path;
  if (target.empty()) {
    throw std::runtime_error("CertManager: cert path is empty");
  }
  ensure_parent_dir(target);
  std::ofstream ofs(target, std::ios::binary | std::ios::trunc);
  if (!ofs) {
    throw std::runtime_error("CertManager: cannot open cert file for write: " + target);
  }
  ofs.write(pem.data(), static_cast<std::streamsize>(pem.size()));
  ofs.close();
  if (!ofs.good()) {
    throw std::runtime_error("CertManager: write cert file failed: " + target);
  }
  // 证书本身是公开的，不必 0600；但保持与私钥一致的可读性。
  chmod_0600(target);
}

}  // namespace edge_agent_transport_http
