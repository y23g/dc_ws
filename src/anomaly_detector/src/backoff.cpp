// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "anomaly_detector/backoff.hpp"

#include <algorithm>

namespace anomaly_detector {

ExponentialBackoff::ExponentialBackoff(int64_t base_ms, int64_t max_ms,
                                       double factor)
    : base_ms_(base_ms), max_ms_(max_ms), factor_(factor), cur_ms_(base_ms) {}

int64_t ExponentialBackoff::next_ms() {
  const int64_t value = cur_ms_;
  cur_ms_ = std::min(max_ms_, static_cast<int64_t>(cur_ms_ * factor_));
  return value;
}

void ExponentialBackoff::reset() { cur_ms_ = base_ms_; }

}  // namespace anomaly_detector
