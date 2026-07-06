// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "time_sync/sync_monitor.hpp"

#include <cstdlib>

namespace time_sync {

SyncMonitor::SyncMonitor(int64_t threshold_ns) : threshold_ns_(threshold_ns) {}

SyncEvaluation SyncMonitor::evaluate(const ClockSample& sample) {
  SyncEvaluation e;
  const bool ok = sample.valid && (std::llabs(sample.offset_ns) < threshold_ns_);
  e.in_sync = ok;

  if (!ok && !in_alert_) {
    e.alert_raised = true;
    in_alert_ = true;
  } else if (ok && in_alert_) {
    e.alert_cleared = true;
    in_alert_ = false;
  }
  return e;
}

}  // namespace time_sync
