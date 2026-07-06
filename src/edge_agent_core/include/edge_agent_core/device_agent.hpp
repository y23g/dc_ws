// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// DeviceAgent 主体 (S02.2, 架构 2.2.2): 四步抽象编排。
// 注册 → 创建会话(本地UUID4) → open_writer/write(adapt+validate+MCAP) → close_session。
#ifndef EDGE_AGENT_CORE__DEVICE_AGENT_HPP_
#define EDGE_AGENT_CORE__DEVICE_AGENT_HPP_

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "edge_agent_core/device_plugin.hpp"
#include "edge_agent_core/mcap_writer.hpp"
#include "edge_agent_core/transport.hpp"
#include "edge_agent_core/types.hpp"

namespace edge_agent_core {

class DeviceAgent {
 public:
  /// transport 可为 nullptr (纯本地录制不上云)。
  DeviceAgent(std::shared_ptr<DevicePlugin> plugin, std::string sn,
              McapWriterConfig writer_config,
              std::shared_ptr<Transport> transport = nullptr);
  ~DeviceAgent();

  /// Step1 设备注册 (IF-23); 无 transport 时返回 ok=false。
  RegisterResult register_device(const std::string& fw_ver,
                                 const std::string& public_key);

  /// Step2 创建会话 (IF-09 本地 UUID4; 有 transport 则同时云端确认 IF-24)。
  Session create_session(const SessionMeta& meta);

  /// Step3a 打开写入器 (登记插件所有 Schema, 准备录制)。
  bool open_writer(const Session& session);

  /// Step3b 写一帧原始数据: plugin.adapt_frame → validate → MCAP。
  /// 返回 false 表示该帧被拒绝(已计入 dropped)或写失败。
  bool write(const std::string& topic, GrtcTimestamp grtc_ts_ns,
             const std::vector<std::byte>& raw);

  /// Step4 关闭会话 (IF-27 触发后续): flush MCAP, 返回本地统计。
  SessionSummary close_session(const Session& session);

  const std::string& sn() const { return sn_; }
  bool writing() const { return writer_ != nullptr; }

 private:
  std::shared_ptr<DevicePlugin> plugin_;
  std::string sn_;
  McapWriterConfig writer_config_;
  std::shared_ptr<Transport> transport_;
  std::unique_ptr<McapBufferWriter> writer_;

  uint64_t frames_total_ = 0;
  uint64_t frames_dropped_ = 0;
};

}  // namespace edge_agent_core

#endif  // EDGE_AGENT_CORE__DEVICE_AGENT_HPP_
