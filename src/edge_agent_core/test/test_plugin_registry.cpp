// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include <memory>

#include "edge_agent_core/plugin_registry.hpp"
#include "fakes.hpp"

using namespace edge_agent_core;

TEST(PluginRegistry, RegisterAndGet) {
  PluginRegistry reg;
  reg.register_plugin(std::make_shared<FakePlugin>());

  EXPECT_EQ(reg.size(), 1u);
  EXPECT_TRUE(reg.contains("fake_device"));
  ASSERT_NE(reg.get("fake_device"), nullptr);
  EXPECT_EQ(reg.get("fake_device")->get_device_type(), "fake_device");
}

TEST(PluginRegistry, UnknownReturnsNull) {
  PluginRegistry reg;
  EXPECT_EQ(reg.get("nope"), nullptr);
  EXPECT_FALSE(reg.contains("nope"));
}

TEST(PluginRegistry, NullIgnored) {
  PluginRegistry reg;
  reg.register_plugin(nullptr);
  EXPECT_EQ(reg.size(), 0u);
}

TEST(PluginRegistry, ReregisterOverwrites) {
  PluginRegistry reg;
  reg.register_plugin(std::make_shared<FakePlugin>());
  reg.register_plugin(std::make_shared<FakePlugin>());
  EXPECT_EQ(reg.size(), 1u);
  EXPECT_EQ(reg.device_types().size(), 1u);
}
