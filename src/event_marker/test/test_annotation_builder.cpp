// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include <gtest/gtest.h>

#include "event_marker/annotation_builder.hpp"

using namespace event_marker;

TEST(AnnotationBuilder, MapsButtonToLabel) {
  AnnotationBuilder b;
  b.set_label(2, 0, "mark");  // 确认键短按
  AnnotationData a;
  ASSERT_TRUE(b.from_button(2, 0, 12345, "sess_1", "EMP-001", &a));
  EXPECT_EQ(a.label, "mark");
  EXPECT_EQ(a.ts_ns, 12345u);
  EXPECT_EQ(a.session_id, "sess_1");
  EXPECT_EQ(a.annotator_id, "EMP-001");
  EXPECT_FLOAT_EQ(a.confidence, 1.0F);
}

TEST(AnnotationBuilder, UnmappedReturnsFalse) {
  AnnotationBuilder b;
  AnnotationData a;
  EXPECT_FALSE(b.from_button(9, 1, 1, "s", "o", &a));
}

TEST(AnnotationBuilder, ManualAnnotation) {
  AnnotationBuilder b;
  const auto a = b.manual("sess_2", "start_grasp", 999, "voice");
  EXPECT_EQ(a.label, "start_grasp");
  EXPECT_EQ(a.ts_ns, 999u);
  EXPECT_EQ(a.annotator_id, "voice");
}

TEST(AnnotationBuilder, DistinctTypesDistinctLabels) {
  AnnotationBuilder b;
  b.set_label(2, 0, "short_mark");
  b.set_label(2, 1, "long_mark");
  AnnotationData a;
  ASSERT_TRUE(b.from_button(2, 1, 1, "s", "o", &a));
  EXPECT_EQ(a.label, "long_mark");
}
