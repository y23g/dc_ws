// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <algorithm>

#include <gtest/gtest.h>

#include "ui/screen_model.hpp"

using namespace ui;

namespace {

bool HasLineContaining(const std::vector<std::string>& lines, const std::string& needle) {
  return std::any_of(lines.begin(), lines.end(), [&](const std::string& line) {
    return line.find(needle) != std::string::npos;
  });
}

}  // namespace

TEST(ScreenModel, RendersSelfTestProgressPage) {
  ScreenModel m;
  m.set_session_state("INIT");
  m.set_battery(95);
  m.set_self_test_progress(30);

  const auto lines = m.render_oled_lines();
  ASSERT_EQ(lines.size(), 8u);
  EXPECT_TRUE(HasLineContaining(lines, "SELF TEST"));
  EXPECT_TRUE(HasLineContaining(lines, "30%"));
  EXPECT_TRUE(HasLineContaining(lines, "CHECKING"));
}

TEST(ScreenModel, RendersRecordingPageWithActions) {
  ScreenModel m;
  m.set_session_state("RECORDING");
  m.set_battery(95);
  m.set_recording_elapsed(38 * 60 + 12);

  const auto lines = m.render_oled_lines();
  ASSERT_EQ(lines.size(), 8u);
  EXPECT_TRUE(HasLineContaining(lines, "REC"));
  EXPECT_TRUE(HasLineContaining(lines, "00:38:12"));
  EXPECT_TRUE(HasLineContaining(lines, "K1 PAUSE"));
  EXPECT_TRUE(HasLineContaining(lines, "K2 STOP"));
}

TEST(ScreenModel, RendersDeviceLostAlertPage) {
  ScreenModel m;
  m.set_alert("BAND-R timeout", true);

  const auto lines = m.render_oled_lines();
  ASSERT_EQ(lines.size(), 8u);
  EXPECT_TRUE(HasLineContaining(lines, "DEVICE LOST"));
  EXPECT_TRUE(HasLineContaining(lines, "BAND-R timeout"));
  EXPECT_TRUE(HasLineContaining(lines, "K1 RETRY"));
}

TEST(ScreenModel, ClipsEveryLineToOledWidth) {
  ScreenModel m;
  m.set_session_state("ERROR");
  m.set_alert("very long error message that must not overflow the display", false);

  const auto lines = m.render_oled_lines();
  ASSERT_EQ(lines.size(), 8u);
  for (const auto& line : lines) {
    EXPECT_LE(line.size(), 21u) << line;
  }
}

TEST(ScreenModel, DirtyTracking) {
  ScreenModel m;
  EXPECT_TRUE(m.dirty());
  m.clear_dirty();
  EXPECT_FALSE(m.dirty());

  m.set_battery(80);
  EXPECT_TRUE(m.dirty());
  m.clear_dirty();

  m.set_battery(80);
  EXPECT_FALSE(m.dirty());
}
