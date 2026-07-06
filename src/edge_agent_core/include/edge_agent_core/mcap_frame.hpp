// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// MCAP 帧与 Schema 抽象 (S02.2 / S02.1 协议文档 §3)。
#ifndef EDGE_AGENT_CORE__MCAP_FRAME_HPP_
#define EDGE_AGENT_CORE__MCAP_FRAME_HPP_

#include <cstddef>
#include <string>
#include <vector>

#include "edge_agent_core/types.hpp"

namespace edge_agent_core {

/// 一个 Topic 的 Schema 定义 (登记到 MCAP 文件头)。
struct McapSchema {
  std::string name;       ///< 如 "edge_agent_msgs/msg/ForceMatrix"
  std::string encoding;   ///< "ros2msg"
  std::string data;       ///< Schema 定义文本
};

/// Topic ↔ Schema 绑定 (一个 Schema 可被多个 Topic 复用, 如左右摄像头)。
struct TopicSchema {
  std::string topic;
  McapSchema schema;
};

/// 一条标准化数据帧 (DevicePlugin::adapt_frame 输出)。
struct McapFrame {
  std::string topic;                  ///< 如 "/band/left/force"
  GrtcTimestamp grtc_ts_ns = 0;       ///< 帧时间戳
  uint32_t seq = 0;                   ///< 帧序号 (丢帧/GAP 检测)
  std::vector<std::byte> payload;     ///< CDR 编码后的帧数据
};

}  // namespace edge_agent_core

#endif  // EDGE_AGENT_CORE__MCAP_FRAME_HPP_
