// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "edge_agent_core/device_agent.hpp"

#include <utility>

#include "edge_agent_core/uuid.hpp"

namespace edge_agent_core {

DeviceAgent::DeviceAgent(std::shared_ptr<DevicePlugin> plugin, std::string sn,
                         McapWriterConfig writer_config,
                         std::shared_ptr<Transport> transport)
    : plugin_(std::move(plugin)),
      sn_(std::move(sn)),
      writer_config_(std::move(writer_config)),
      transport_(std::move(transport)) {}

DeviceAgent::~DeviceAgent() = default;

RegisterResult DeviceAgent::register_device(const std::string& fw_ver,
                                            const std::string& public_key) {
  if (!transport_) return {false, "", "no transport configured"};
  RegisterRequest req;
  req.sn = sn_;
  req.device_type = plugin_->get_device_type();
  req.fw_ver = fw_ver;
  req.public_key = public_key;
  return transport_->register_device(req);
}

Session DeviceAgent::create_session(const SessionMeta& meta) {
  // 本地 UUID4, 离线创建 (IF-09); 云端确认由上传服务 S09 在上传时完成。
  Session session;
  session.session_id = generate_uuid4();
  session.meta = meta;
  session.storage_path = writer_config_.directory;
  return session;
}

bool DeviceAgent::open_writer(const Session& session) {
  (void)session;
  if (!plugin_) return false;
  writer_ = std::make_unique<McapBufferWriter>(writer_config_);
  if (!writer_->open()) {
    writer_.reset();
    return false;
  }
  for (const auto& ts : plugin_->get_schemas()) {
    writer_->register_schema(ts.topic, ts.schema);
  }
  frames_total_ = 0;
  frames_dropped_ = 0;
  return true;
}

bool DeviceAgent::write(const std::string& topic, GrtcTimestamp grtc_ts_ns,
                        const std::vector<std::byte>& raw) {
  if (!writer_ || !plugin_) return false;
  ++frames_total_;

  McapFrame frame = plugin_->adapt_frame(raw, topic);
  frame.topic = topic;
  if (frame.grtc_ts_ns == 0) frame.grtc_ts_ns = grtc_ts_ns;  // 插件未填则用入参

  const ValidationResult v = plugin_->validate_frame(frame);
  if (!v.accepted()) {
    ++frames_dropped_;
    return false;
  }
  return writer_->write(frame);
}

SessionSummary DeviceAgent::close_session(const Session& session) {
  SessionSummary summary;
  summary.session_id = session.session_id;
  if (writer_) {
    writer_->close();
    summary.files = writer_->files();
    summary.bytes_written = writer_->bytes_written();
    writer_.reset();
  }
  summary.frames_total = frames_total_;
  summary.frames_dropped = frames_dropped_;
  return summary;
}

}  // namespace edge_agent_core
