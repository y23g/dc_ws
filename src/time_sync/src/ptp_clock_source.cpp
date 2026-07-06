// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "time_sync/ptp_clock_source.hpp"

#include <array>
#include <chrono>
#include <cstdio>
#include <memory>
#include <sstream>
#include <string>
#include <utility>

namespace time_sync {

PtpClockSource::PtpClockSource(uint8_t master_id, std::string pmc_command)
    : master_id_(master_id), pmc_command_(std::move(pmc_command)) {}

bool PtpClockSource::parse_offset(const std::string& pmc_output,
                                  int64_t* offset_ns) {
  // pmc TIME_STATUS_NP 输出含一行: "  master_offset           <ns>"
  std::istringstream iss(pmc_output);
  std::string token;
  while (iss >> token) {
    if (token == "master_offset") {
      int64_t value = 0;
      if (iss >> value) {
        if (offset_ns) *offset_ns = value;
        return true;
      }
      return false;
    }
  }
  return false;
}

ClockSample PtpClockSource::sample() {
  ClockSample s;
  s.master_id = master_id_;
  s.grtc_ts_ns = static_cast<uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(
          std::chrono::system_clock::now().time_since_epoch())
          .count());

  std::array<char, 256> buf{};
  std::string out;
  std::unique_ptr<FILE, int (*)(FILE*)> pipe(popen(pmc_command_.c_str(), "r"),
                                             pclose);
  if (!pipe) return s;  // valid 仍为 false
  while (std::fgets(buf.data(), static_cast<int>(buf.size()), pipe.get())) {
    out += buf.data();
  }

  int64_t offset = 0;
  if (parse_offset(out, &offset)) {
    s.offset_ns = offset;
    s.valid = true;
  }
  return s;
}

}  // namespace time_sync
