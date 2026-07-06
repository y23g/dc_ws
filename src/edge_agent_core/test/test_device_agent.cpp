// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include <filesystem>
#include <memory>
#include <string>

#include "edge_agent_core/device_agent.hpp"
#include "fakes.hpp"

namespace fs = std::filesystem;
using namespace edge_agent_core;

namespace {
McapWriterConfig tmp_cfg(const std::string& tag) {
  McapWriterConfig cfg;
  cfg.directory = (fs::temp_directory_path() /
                   ("eac_agent_" + tag + "_" + std::to_string(::getpid())))
                      .string();
  return cfg;
}
}  // namespace

TEST(DeviceAgent, CreateSessionLocalUuid) {
  DeviceAgent agent(std::make_shared<FakePlugin>(), "SPACE-001",
                    tmp_cfg("sess"));
  const Session s = agent.create_session({"EMP-001", "line_A", {}, 42});
  EXPECT_TRUE(s.valid());
  EXPECT_EQ(s.session_id.size(), 36u);
  EXPECT_EQ(s.meta.operator_id, "EMP-001");
}

TEST(DeviceAgent, RegisterRequiresTransport) {
  DeviceAgent agent(std::make_shared<FakePlugin>(), "SPACE-001",
                    tmp_cfg("noreg"));
  const RegisterResult r = agent.register_device("fw1.0", "PUBKEY");
  EXPECT_FALSE(r.ok);
}

TEST(DeviceAgent, RegisterWithTransport) {
  auto transport = std::make_shared<InMemoryTransport>();
  DeviceAgent agent(std::make_shared<FakePlugin>(), "SPACE-007",
                    tmp_cfg("reg"), transport);
  const RegisterResult r = agent.register_device("fw1.0", "PUBKEY");
  EXPECT_TRUE(r.ok);
  EXPECT_EQ(r.device_cert, "CERT-SPACE-007");
  EXPECT_EQ(transport->last_sn, "SPACE-007");
}

TEST(DeviceAgent, FullRecordFlow) {
  const auto cfg = tmp_cfg("flow");
  DeviceAgent agent(std::make_shared<FakePlugin>(), "SPACE-001", cfg);

  const Session s = agent.create_session({"EMP-001", "line_A", {}, 0});
  ASSERT_TRUE(agent.open_writer(s));
  EXPECT_TRUE(agent.writing());

  for (int i = 0; i < 10; ++i) {
    EXPECT_TRUE(agent.write("/fake/data", 1000 + i, make_payload(1000 + i, i)));
  }
  // 空 payload → 插件拒绝 → 计入 dropped。
  EXPECT_FALSE(agent.write("/fake/data", 9999, {}));

  const SessionSummary sum = agent.close_session(s);
  EXPECT_EQ(sum.session_id, s.session_id);
  EXPECT_EQ(sum.frames_total, 11u);
  EXPECT_EQ(sum.frames_dropped, 1u);
  EXPECT_EQ(sum.files.size(), 1u);
  EXPECT_GT(sum.bytes_written, 0u);
  EXPECT_FALSE(agent.writing());

  fs::remove_all(cfg.directory);
}
