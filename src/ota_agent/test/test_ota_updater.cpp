// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "crypto/rsa.hpp"
#include "ota_agent/manifest.hpp"
#include "ota_agent/ota_updater.hpp"

namespace fs = std::filesystem;
using namespace ota_agent;

namespace {
std::string write_image(const std::string& tag, const std::string& content) {
  const auto path = (fs::temp_directory_path() /
                     ("ota_" + tag + "_" + std::to_string(::getpid()) + ".img"))
                        .string();
  std::ofstream f(path, std::ios::binary);
  f << content;
  return path;
}
}  // namespace

class OtaUpdaterTest : public ::testing::Test {
 protected:
  void SetUp() override {
    ASSERT_TRUE(crypto::rsa_generate(&priv, &pub, 2048));
    base = (fs::temp_directory_path() /
            ("otaslots_" + std::to_string(::getpid())))
               .string();
  }
  void TearDown() override {
    std::error_code ec;
    fs::remove_all(base, ec);
  }
  std::string priv, pub, base;
};

TEST_F(OtaUpdaterTest, AppliesSignedImage) {
  const auto img = write_image("good", "FIRMWARE-V2-BYTES");
  OtaManifest m;
  ASSERT_TRUE(OtaManifest::create(img, "2.0.0", priv, &m));

  SlotManager slots;
  FileImageWriter writer(base);
  OtaUpdater up(pub, &slots, &writer);

  const auto r = up.apply(m, img);
  ASSERT_TRUE(r.ok) << r.error;
  EXPECT_EQ(r.target, Slot::kB);
  EXPECT_TRUE(slots.update_pending());
  EXPECT_TRUE(fs::exists(writer.slot_path(Slot::kB)));

  up.confirm();
  EXPECT_EQ(slots.active(), Slot::kB);
  fs::remove(img);
}

TEST_F(OtaUpdaterTest, RejectsTamperedImage) {
  const auto img = write_image("tamper", "ORIGINAL");
  OtaManifest m;
  ASSERT_TRUE(OtaManifest::create(img, "2.0.0", priv, &m));

  // 篡改镜像内容 → SHA256 不符。
  {
    std::ofstream f(img, std::ios::binary);
    f << "HACKED!!";
  }

  SlotManager slots;
  FileImageWriter writer(base);
  OtaUpdater up(pub, &slots, &writer);

  const auto r = up.apply(m, img);
  EXPECT_FALSE(r.ok);
  EXPECT_FALSE(slots.update_pending());
  fs::remove(img);
}

TEST_F(OtaUpdaterTest, RejectsWrongSignerKey) {
  const auto img = write_image("wrongkey", "FW");
  OtaManifest m;
  ASSERT_TRUE(OtaManifest::create(img, "2.0.0", priv, &m));

  std::string priv2, pub2;
  ASSERT_TRUE(crypto::rsa_generate(&priv2, &pub2, 2048));

  SlotManager slots;
  FileImageWriter writer(base);
  OtaUpdater up(pub2, &slots, &writer);  // 用错误公钥验签

  EXPECT_FALSE(up.apply(m, img).ok);
  fs::remove(img);
}

TEST_F(OtaUpdaterTest, ManifestPersistRoundTrip) {
  const auto img = write_image("persist", "DATA");
  OtaManifest m;
  ASSERT_TRUE(OtaManifest::create(img, "3.1.4", priv, &m));
  const auto mpath = base + ".manifest";
  fs::create_directories(base);
  ASSERT_TRUE(m.save(mpath));

  OtaManifest loaded;
  ASSERT_TRUE(loaded.load(mpath));
  EXPECT_EQ(loaded.version, "3.1.4");
  EXPECT_EQ(loaded.image_sha256_hex, m.image_sha256_hex);
  EXPECT_TRUE(loaded.verify(pub, img));
  fs::remove(img);
  fs::remove(mpath);
}
