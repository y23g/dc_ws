// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 假手套插件实现。

#include "fake_device_plugin/fake_glove_plugin.hpp"

#include <chrono>

#include "edge_agent_msgs/msg/flex_data.hpp"
#include "edge_agent_msgs/msg/force_matrix.hpp"
#include "rclcpp/serialization.hpp"
#include "rclcpp/serialized_message.hpp"

namespace fake_device_plugin {

using edge_agent_core::McapFrame;
using edge_agent_core::McapSchema;
using edge_agent_core::TopicSchema;
using edge_agent_core::ValidationResult;

// ─── CDR 序列化工具 ───
// 直接操作 ROS2 消息的 CDR 序列化，这样写入 MCAP 的是标准 ROS2 CDR 格式。

namespace {

std::vector<std::byte> serialize_force_matrix(
    const edge_agent_msgs::msg::ForceMatrix& msg) {
  rclcpp::Serialization<edge_agent_msgs::msg::ForceMatrix> ser;
  rclcpp::SerializedMessage s;
  ser.serialize_message(&msg, &s);
  const auto& rcl = s.get_rcl_serialized_message();
  const auto* begin = reinterpret_cast<const std::byte*>(rcl.buffer);
  return std::vector<std::byte>(begin, begin + rcl.buffer_length);
}

std::vector<std::byte> serialize_flex_data(
    const edge_agent_msgs::msg::FlexData& msg) {
  rclcpp::Serialization<edge_agent_msgs::msg::FlexData> ser;
  rclcpp::SerializedMessage s;
  ser.serialize_message(&msg, &s);
  const auto& rcl = s.get_rcl_serialized_message();
  const auto* begin = reinterpret_cast<const std::byte*>(rcl.buffer);
  return std::vector<std::byte>(begin, begin + rcl.buffer_length);
}

}  // namespace

// ─── 插件主体 ───

FakeGlovePlugin::FakeGlovePlugin(uint64_t start_ts_ns) : base_ts_ns_(start_ts_ns) {
  if (base_ts_ns_ == 0) {
    // 用系统时钟初始化一个假的 GRTC 基准
    auto now = std::chrono::steady_clock::now().time_since_epoch();
    base_ts_ns_ =
        static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(now).count());
  }
}

std::string FakeGlovePlugin::get_device_type() const {
  return "fake_glove";
}

std::vector<TopicSchema> FakeGlovePlugin::get_schemas() const {
  McapSchema force_schema;
  force_schema.name = "edge_agent_msgs/msg/ForceMatrix";
  force_schema.encoding = "ros2msg";
  force_schema.data =
      "uint64 grtc_ts_ns\n"
      "uint16[256] matrix\n"
      "uint32 seq\n";

  McapSchema flex_schema;
  flex_schema.name = "edge_agent_msgs/msg/FlexData";
  flex_schema.encoding = "ros2msg";
  flex_schema.data =
      "uint64 grtc_ts_ns\n"
      "uint16[10] channels\n"
      "uint32 seq\n";

  return {
      {"/glove/force", force_schema},
      {"/glove/flex", flex_schema},
  };
}

McapFrame FakeGlovePlugin::adapt_frame(
    const std::vector<std::byte>& raw,
    const std::string& topic) {
  // 这里 raw 已经是序列化后的 CDR 数据 (由 make_force_frame/make_flex_frame 预生成)。
  McapFrame f;
  f.topic = topic;
  f.payload = raw;
  // 从 raw 中提取时间戳和序号 (根据消息格式的前 8 字节是 grtc_ts_ns)
  // 由于我们已经通过 make_force_frame 构造了完整的 raw，
  // 时间戳和序号由调用方设定，raw 的前字段就是它们。
  if (raw.size() >= 12) {
    // grtc_ts_ns 在前 8 字节 (小端)
    uint64_t ts = 0;
    for (int i = 0; i < 8; ++i) {
      ts |= static_cast<uint64_t>(static_cast<unsigned char>(raw[i])) << (8 * i);
    }
    f.grtc_ts_ns = ts;
    // seq 在第 8-11 字节（对于 ForceMatrix, matrix 在中间占了 512 字节）
    // 这里简化：直接相信 caller 设的时间戳
  }
  return f;
}

ValidationResult FakeGlovePlugin::validate_frame(const McapFrame& frame) {
  if (frame.payload.empty()) {
    return ValidationResult::reject("空帧");
  }
  if (frame.topic.empty()) {
    return ValidationResult::reject("话题名为空");
  }
  return ValidationResult::accept();
}

// ─── 数据生成 ───

McapFrame FakeGlovePlugin::make_force_frame() {
  edge_agent_msgs::msg::ForceMatrix msg;
  msg.grtc_ts_ns = base_ts_ns_ + static_cast<uint64_t>(force_seq_) * 10'000'000ULL;  // 100Hz = 10ms
  msg.seq = force_seq_++;

  // 模拟一个"握拳"力模式: 中心区域有力, 边缘弱
  for (size_t row = 0; row < 16; ++row) {
    for (size_t col = 0; col < 16; ++col) {
      // 中心 8x8 区域模拟握力
      float dx = (static_cast<float>(row) - 7.5f) / 4.0f;
      float dy = (static_cast<float>(col) - 7.5f) / 4.0f;
      float val = std::exp(-(dx * dx + dy * dy)) * 4095.0f;
      // 加一点随机噪声
      val += (static_cast<float>(rand() % 100) - 50.0f);
      val = std::max(0.0f, std::min(val, 4095.0f));
      msg.matrix[row * 16 + col] = static_cast<uint16_t>(val);
    }
  }

  McapFrame f;
  f.topic = "/glove/force";
  f.grtc_ts_ns = msg.grtc_ts_ns;
  f.seq = msg.seq;
  f.payload = serialize_force_matrix(msg);
  return f;
}

McapFrame FakeGlovePlugin::make_flex_frame() {
  edge_agent_msgs::msg::FlexData msg;
  msg.grtc_ts_ns = base_ts_ns_ + static_cast<uint64_t>(flex_seq_) * 5'000'000ULL;  // 200Hz = 5ms
  msg.seq = flex_seq_++;

  // 模拟手指弯曲: 五根手指依次卷曲的正弦波
  for (size_t i = 0; i < 10; ++i) {
    float phase = static_cast<float>(i) * 0.628f;  // 每个通道相位偏移
    float val = std::sin(static_cast<float>(flex_seq_) * 0.05f + phase) * 1024.0f + 1024.0f;
    msg.channels[i] = static_cast<uint16_t>(val);
  }

  McapFrame f;
  f.topic = "/glove/flex";
  f.grtc_ts_ns = msg.grtc_ts_ns;
  f.seq = msg.seq;
  f.payload = serialize_flex_data(msg);
  return f;
}

}  // namespace fake_device_plugin
