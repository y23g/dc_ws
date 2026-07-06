// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include "edge_agent_msgs/msg/button_event.hpp"
#include "event_marker/button_recognizer.hpp"

using namespace event_marker;

constexpr uint64_t kMs = 1'000'000;
constexpr uint64_t kLong = 800 * kMs;  // 0.8s

TEST(ButtonRecognizer, ShortPress) {
  ButtonRecognizer r(kLong);
  r.on_press(1, 0);
  auto out = r.on_release(1, 100 * kMs);  // 0.1s < 0.8s
  ASSERT_EQ(out.size(), 1u);
  EXPECT_EQ(out[0].type, EventType::kShort);
  EXPECT_EQ(out[0].button_id, 1);
}

TEST(ButtonRecognizer, LongPress) {
  ButtonRecognizer r(kLong);
  r.on_press(1, 0);
  auto out = r.on_release(1, 1000 * kMs);  // 1s >= 0.8s
  ASSERT_EQ(out.size(), 1u);
  EXPECT_EQ(out[0].type, EventType::kLong);
}

TEST(ButtonRecognizer, ComboWhenOverlapping) {
  ButtonRecognizer r(kLong);
  r.on_press(1, 0);
  r.on_press(2, 50 * kMs);          // 2 在 1 按住时按下 → 组合
  auto o2 = r.on_release(2, 100 * kMs);
  auto o1 = r.on_release(1, 150 * kMs);
  ASSERT_EQ(o2.size(), 1u);
  ASSERT_EQ(o1.size(), 1u);
  EXPECT_EQ(o2[0].type, EventType::kCombo);
  EXPECT_EQ(o1[0].type, EventType::kCombo);
}

TEST(ButtonRecognizer, ReleaseWithoutPressIgnored) {
  ButtonRecognizer r(kLong);
  EXPECT_TRUE(r.on_release(5, 100).empty());
}

TEST(ButtonRecognizer, EnumMatchesMsg) {
  using B = edge_agent_msgs::msg::ButtonEvent;
  EXPECT_EQ(static_cast<uint8_t>(EventType::kShort), B::EVENT_SHORT_PRESS);
  EXPECT_EQ(static_cast<uint8_t>(EventType::kLong), B::EVENT_LONG_PRESS);
  EXPECT_EQ(static_cast<uint8_t>(EventType::kCombo), B::EVENT_COMBO);
}
