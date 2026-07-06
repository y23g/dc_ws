// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// S02.1 封包策略落地验证 / MCAP round-trip。
//
// 流程: 构造 ForceMatrix → CDR 序列化 → 按 LZ4 chunk + ros2msg schema 写入 .mcap
//       → 读回 → 反序列化 → 逐字段比对。退出码 0 = 通过。
//
// 验证封包策略 (S02.1 协议文档 §2): LZ4 压缩、chunk 大小、log_time=grtc_ts_ns、
// 每 channel sequence 递增、message 编码 cdr / schema 编码 ros2msg。

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include "rclcpp/rclcpp.hpp"
#include "rclcpp/serialization.hpp"
#include "rclcpp/serialized_message.hpp"

#include "edge_agent_msgs/msg/force_matrix.hpp"

#define MCAP_COMPRESSION_NO_ZSTD  // 仅用 LZ4, 避免引入 zstd 依赖
#include "mcap/reader.hpp"
#include "mcap/writer.hpp"

namespace {

constexpr int kNumMessages = 50;
constexpr uint64_t kBaseTs = 1'700'000'000'000'000'000ULL;  // 任意 GRTC 起点(ns)
constexpr uint64_t kPeriodNs = 10'000'000ULL;               // 100Hz → 10ms

using ForceMatrix = edge_agent_msgs::msg::ForceMatrix;

// ForceMatrix.msg 的 ros2msg schema 文本(编码 ros2msg)。
constexpr const char* kSchemaText =
    "uint64 grtc_ts_ns\n"
    "uint16[256] matrix\n"
    "uint32 seq\n";

ForceMatrix make_frame(int i) {
  ForceMatrix m;
  m.grtc_ts_ns = kBaseTs + static_cast<uint64_t>(i) * kPeriodNs;
  m.seq = static_cast<uint32_t>(i);
  for (size_t k = 0; k < m.matrix.size(); ++k) {
    m.matrix[k] = static_cast<uint16_t>((i * 7 + k) & 0xFFFF);
  }
  return m;
}

bool frames_equal(const ForceMatrix& a, const ForceMatrix& b) {
  return a.grtc_ts_ns == b.grtc_ts_ns && a.seq == b.seq && a.matrix == b.matrix;
}

int write_file(const std::string& path) {
  mcap::McapWriter writer;
  mcap::McapWriterOptions opts("ros2");
  opts.compression = mcap::Compression::Lz4;
  opts.chunkSize = 4 * 1024 * 1024;  // 4MB chunk (IF-39)

  const auto status = writer.open(path, opts);
  if (!status.ok()) {
    std::fprintf(stderr, "[FAIL] 打开写入失败: %s\n", status.message.c_str());
    return 1;
  }

  mcap::Schema schema("edge_agent_msgs/msg/ForceMatrix", "ros2msg", kSchemaText);
  writer.addSchema(schema);

  mcap::Channel channel("/band/left/force", "cdr", schema.id);
  writer.addChannel(channel);

  rclcpp::Serialization<ForceMatrix> serializer;
  for (int i = 0; i < kNumMessages; ++i) {
    const ForceMatrix frame = make_frame(i);
    rclcpp::SerializedMessage serialized;
    serializer.serialize_message(&frame, &serialized);
    const auto& rcl = serialized.get_rcl_serialized_message();

    mcap::Message msg;
    msg.channelId = channel.id;
    msg.sequence = static_cast<uint32_t>(i);
    msg.logTime = frame.grtc_ts_ns;       // log_time = grtc_ts_ns (§2)
    msg.publishTime = frame.grtc_ts_ns;
    msg.data = reinterpret_cast<const std::byte*>(rcl.buffer);
    msg.dataSize = rcl.buffer_length;

    const auto wstatus = writer.write(msg);
    if (!wstatus.ok()) {
      std::fprintf(stderr, "[FAIL] 写帧 %d 失败: %s\n", i, wstatus.message.c_str());
      writer.close();
      return 1;
    }
  }
  writer.close();
  return 0;
}

int read_and_verify(const std::string& path) {
  mcap::McapReader reader;
  const auto status = reader.open(path);
  if (!status.ok()) {
    std::fprintf(stderr, "[FAIL] 打开读取失败: %s\n", status.message.c_str());
    return 1;
  }

  rclcpp::Serialization<ForceMatrix> serializer;
  int count = 0;
  bool ok = true;
  auto view = reader.readMessages();
  for (auto it = view.begin(); it != view.end(); ++it) {
    const ForceMatrix expected = make_frame(count);

    rclcpp::SerializedMessage serialized(it->message.dataSize);
    auto& rcl = serialized.get_rcl_serialized_message();
    std::memcpy(rcl.buffer, it->message.data, it->message.dataSize);
    rcl.buffer_length = it->message.dataSize;

    ForceMatrix actual;
    serializer.deserialize_message(&serialized, &actual);

    if (it->message.logTime != expected.grtc_ts_ns || !frames_equal(actual, expected)) {
      std::fprintf(stderr, "[FAIL] 第 %d 帧比对不一致\n", count);
      ok = false;
      break;
    }
    ++count;
  }
  reader.close();

  if (ok && count != kNumMessages) {
    std::fprintf(stderr, "[FAIL] 帧数 %d != %d\n", count, kNumMessages);
    ok = false;
  }
  if (!ok) return 1;

  std::printf("[ OK ] MCAP round-trip: %d 帧 LZ4 封包+读回校验通过\n", count);
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  auto node = std::make_shared<rclcpp::Node>("mcap_roundtrip");
  const std::string path = (argc > 1) ? argv[1] : "/tmp/edge_agent_roundtrip.mcap";
  int rc = write_file(path);
  if (rc != 0) { rclcpp::shutdown(); return rc; }
  rc = read_and_verify(path);
  rclcpp::shutdown();
  return rc;
}
