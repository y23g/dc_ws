// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
#include "cloud_bridge_ros/session_bridge_node.hpp"

#include <sqlite3.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_set>
#include <vector>

#include "crypto/sha256.hpp"
#include "edge_agent_core/uuid.hpp"
#include "uploader/file_chunker.hpp"

namespace cloud_bridge_ros {
namespace {

namespace fs = std::filesystem;
using edge_agent_msgs::msg::SessionState;

struct PendingRow {
  std::string local_session_id;
  std::string cloud_session_id;
  std::string mcap_path;
  std::string file_sha256;
  std::string status;
  int attempt_count = 0;
};

int ExecSql(sqlite3* db, const std::string& sql) {
  char* error = nullptr;
  const int rc = sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &error);
  if (error != nullptr) sqlite3_free(error);
  return rc;
}

void EnsureParentDir(const std::string& path) {
  const fs::path parent = fs::path(path).parent_path();
  if (!parent.empty()) fs::create_directories(parent);
}

void EnsureDb(const CloudBridgeConfig& config) {
  EnsureParentDir(config.pending_db);
  sqlite3* db = nullptr;
  if (sqlite3_open(config.pending_db.c_str(), &db) != SQLITE_OK) {
    if (db) sqlite3_close(db);
    return;
  }
  ExecSql(db,
          "CREATE TABLE IF NOT EXISTS pending_uploads ("
          "local_session_id TEXT PRIMARY KEY,"
          "cloud_session_id TEXT,"
          "mcap_path TEXT NOT NULL,"
          "file_sha256 TEXT,"
          "status TEXT NOT NULL,"
          "uploaded_at INTEGER,"
          "last_error TEXT,"
          "attempt_count INTEGER NOT NULL DEFAULT 0,"
          "updated_at INTEGER NOT NULL DEFAULT (strftime('%s','now'))"
          ");");
  sqlite3_close(db);
}

void UpsertPending(const CloudBridgeConfig& config, const PendingRow& row,
                   const std::string& error) {
  EnsureDb(config);
  sqlite3* db = nullptr;
  if (sqlite3_open(config.pending_db.c_str(), &db) != SQLITE_OK) {
    if (db) sqlite3_close(db);
    return;
  }
  sqlite3_stmt* stmt = nullptr;
  const char* sql =
      "INSERT INTO pending_uploads "
      "(local_session_id, cloud_session_id, mcap_path, file_sha256, status, "
      "last_error, attempt_count, updated_at) "
      "VALUES (?, ?, ?, ?, ?, ?, ?, strftime('%s','now')) "
      "ON CONFLICT(local_session_id) DO UPDATE SET "
      "cloud_session_id=excluded.cloud_session_id,"
      "mcap_path=excluded.mcap_path,"
      "file_sha256=excluded.file_sha256,"
      "status=excluded.status,"
      "last_error=excluded.last_error,"
      "attempt_count=excluded.attempt_count,"
      "updated_at=strftime('%s','now');";
  if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
    sqlite3_bind_text(stmt, 1, row.local_session_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, row.cloud_session_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, row.mcap_path.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, row.file_sha256.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, row.status.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 6, error.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 7, row.attempt_count);
    sqlite3_step(stmt);
  }
  if (stmt) sqlite3_finalize(stmt);
  sqlite3_close(db);
}

void MarkUploaded(const CloudBridgeConfig& config, const PendingRow& row) {
  EnsureDb(config);
  sqlite3* db = nullptr;
  if (sqlite3_open(config.pending_db.c_str(), &db) != SQLITE_OK) {
    if (db) sqlite3_close(db);
    return;
  }
  sqlite3_stmt* stmt = nullptr;
  const char* sql =
      "UPDATE pending_uploads SET cloud_session_id=?, file_sha256=?, "
      "status='UPLOADED', uploaded_at=strftime('%s','now'), last_error='', "
      "updated_at=strftime('%s','now') WHERE local_session_id=?;";
  if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
    sqlite3_bind_text(stmt, 1, row.cloud_session_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, row.file_sha256.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, row.local_session_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(stmt);
  }
  if (stmt) sqlite3_finalize(stmt);
  sqlite3_close(db);
}

std::vector<PendingRow> LoadPendingRows(const CloudBridgeConfig& config) {
  EnsureDb(config);
  std::vector<PendingRow> rows;
  sqlite3* db = nullptr;
  if (sqlite3_open(config.pending_db.c_str(), &db) != SQLITE_OK) {
    if (db) sqlite3_close(db);
    return rows;
  }
  sqlite3_stmt* stmt = nullptr;
  const char* sql =
      "SELECT local_session_id, cloud_session_id, mcap_path, file_sha256, "
      "status, attempt_count FROM pending_uploads "
      "WHERE status IN ('PENDING','FAILED_RETRYABLE') "
      "ORDER BY updated_at ASC LIMIT 5;";
  if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
    while (sqlite3_step(stmt) == SQLITE_ROW) {
      PendingRow row;
      row.local_session_id =
          reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
      const auto* cloud = sqlite3_column_text(stmt, 1);
      const auto* path = sqlite3_column_text(stmt, 2);
      const auto* sha = sqlite3_column_text(stmt, 3);
      const auto* status = sqlite3_column_text(stmt, 4);
      row.cloud_session_id = cloud ? reinterpret_cast<const char*>(cloud) : "";
      row.mcap_path = path ? reinterpret_cast<const char*>(path) : "";
      row.file_sha256 = sha ? reinterpret_cast<const char*>(sha) : "";
      row.status = status ? reinterpret_cast<const char*>(status) : "PENDING";
      row.attempt_count = sqlite3_column_int(stmt, 5);
      rows.push_back(row);
    }
  }
  if (stmt) sqlite3_finalize(stmt);
  sqlite3_close(db);
  return rows;
}

std::string LatestMcapUnder(const std::string& root) {
  fs::path best;
  fs::file_time_type best_time{};
  if (!fs::exists(root)) return "";
  for (const auto& entry : fs::recursive_directory_iterator(root)) {
    if (!entry.is_regular_file() || entry.path().extension() != ".mcap") {
      continue;
    }
    const auto t = entry.last_write_time();
    if (best.empty() || t > best_time) {
      best = entry.path();
      best_time = t;
    }
  }
  return best.empty() ? "" : best.string();
}

edge_agent_core::Session ToCoreSession(const CloudBridgeConfig& config,
                                       const SessionState& msg,
                                       const std::string& local_id) {
  edge_agent_core::Session session;
  session.session_id = local_id;
  session.operator_name =
      msg.operator_id.empty() ? config.operator_id : msg.operator_id;
  session.meta.operator_id = session.operator_name;
  session.meta.scene = msg.scene.empty() ? config.scene_label : msg.scene;
  session.meta.devices.push_back(config.device_sn);
  session.meta.start_ts_ns =
      msg.start_ts_ns == 0
          ? static_cast<uint64_t>(
                std::chrono::system_clock::now().time_since_epoch().count())
          : msg.start_ts_ns;
  return session;
}

}  // namespace

SessionBridgeNode::SessionBridgeNode(
    std::shared_ptr<edge_agent_core::Transport> transport,
    const rclcpp::NodeOptions& options)
    : Node("session_bridge_node", options) {
  config_ = LoadCloudBridgeConfig(this);
  transport_ = transport ? std::move(transport) : CreateHttpTransport(config_);
  EnsureDb(config_);
  sub_ = create_subscription<SessionState>(
      "/session/state", 10,
      [this](const SessionState::SharedPtr msg) { OnState(msg); });
  upload_state_pub_ = create_publisher<std_msgs::msg::String>(
      "/cloud/upload_state", rclcpp::QoS(1).transient_local().reliable());
  retry_timer_ = create_wall_timer(std::chrono::minutes(10), [this] {
    RetryPendingUploads();
  });
  startup_retry_timer_ = create_wall_timer(std::chrono::seconds(20), [this] {
    startup_retry_timer_->cancel();
    RetryPendingUploads();
  });
  RCLCPP_INFO(get_logger(),
              "session_bridge_node ready: mcap_root=%s pending_db=%s",
              config_.mcap_root.c_str(), config_.pending_db.c_str());
}

void SessionBridgeNode::PublishUploadState(const std::string& state) {
  std_msgs::msg::String msg;
  msg.data = state;
  upload_state_pub_->publish(msg);
}

void SessionBridgeNode::OnState(const SessionState::SharedPtr msg) {
  if (msg->state == SessionState::STATE_RECORDING ||
      msg->state == SessionState::STATE_READY ||
      msg->state == SessionState::STATE_PAUSED) {
    last_session_ = *msg;
  }
  if (msg->state != SessionState::STATE_STOPPING) return;
  last_session_ = *msg;
  {
    std::lock_guard<std::mutex> lock(upload_mutex_);
    if (upload_running_) {
      RCLCPP_WARN(get_logger(), "upload already running; ignore STOPPING");
      return;
    }
    upload_running_ = true;
  }
  std::thread([this, state = *msg] {
    UploadLatestForSession(state);
    std::lock_guard<std::mutex> lock(upload_mutex_);
    upload_running_ = false;
  }).detach();
}

bool SessionBridgeNode::UploadRecord(
    const std::string& local_session_id, const std::string& cloud_session_id,
    const std::string& mcap_path, const edge_agent_core::Session& session,
    std::string* final_cloud_session_id, std::string* file_sha256,
    std::string* error) {
  if (!fs::exists(mcap_path)) {
    *error = "MCAP file does not exist: " + mcap_path;
    return false;
  }
  std::string cloud_id = cloud_session_id;
  if (cloud_id.empty()) {
    cloud_id = transport_->create_session(session);
    if (cloud_id.empty()) {
      *error = "create cloud session failed";
      return false;
    }
  }
  uploader::FileChunker chunker(mcap_path, config_.chunk_size_bytes);
  if (!chunker.open()) {
    *error = "cannot open MCAP: " + mcap_path;
    return false;
  }
  const auto received_vec = transport_->get_received_chunks(cloud_id);
  const std::unordered_set<uint32_t> received(received_vec.begin(),
                                              received_vec.end());
  std::vector<uint8_t> buffer;
  for (uint32_t index = 0; index < chunker.total_chunks(); ++index) {
    if (received.count(index) != 0) continue;
    if (!chunker.read_chunk(index, &buffer)) {
      *error = "read chunk failed: " + std::to_string(index);
      return false;
    }
    const std::string chunk_sha = crypto::sha256_hex(buffer.data(), buffer.size());
    const std::vector<std::byte> bytes(
        reinterpret_cast<const std::byte*>(buffer.data()),
        reinterpret_cast<const std::byte*>(buffer.data()) + buffer.size());
    bool sent = false;
    std::string last_error;
    for (int attempt = 0; attempt < 4; ++attempt) {
      const auto result = transport_->upload_chunk(
          cloud_id, index, chunker.total_chunks(), chunk_sha, bytes);
      if (result.ok) {
        sent = true;
        break;
      }
      last_error = result.error;
      std::this_thread::sleep_for(std::chrono::seconds(1 << attempt));
    }
    if (!sent) {
      *error = "upload chunk " + std::to_string(index) + " failed: " + last_error;
      *final_cloud_session_id = cloud_id;
      return false;
    }
  }
  *file_sha256 = chunker.file_sha256_hex();
  const auto summary = transport_->complete(cloud_id, *file_sha256);
  if (summary.session_id.empty()) {
    *error = "complete upload failed";
    *final_cloud_session_id = cloud_id;
    return false;
  }
  edge_agent_core::SessionUpdate update;
  update.status = "COMPLETED";
  update.end_ts_ns = static_cast<uint64_t>(
      std::chrono::system_clock::now().time_since_epoch().count());
  transport_->update_session(cloud_id, update);
  *final_cloud_session_id = cloud_id;
  (void)local_session_id;
  return true;
}

void SessionBridgeNode::UploadLatestForSession(SessionState msg) {
  PublishUploadState("UPLOADING");
  std::this_thread::sleep_for(std::chrono::seconds(3));
  const std::string mcap_path = LatestMcapUnder(config_.mcap_root);
  const std::string local_id =
      msg.session_id.empty() ? edge_agent_core::generate_uuid4()
                             : msg.session_id;
  const auto session = ToCoreSession(config_, msg, local_id);
  PendingRow row;
  row.local_session_id = local_id;
  row.mcap_path = mcap_path;
  row.status = "PENDING";
  UpsertPending(config_, row, "");
  std::string cloud_id;
  std::string sha;
  std::string error;
  if (UploadRecord(local_id, "", mcap_path, session, &cloud_id, &sha, &error)) {
    row.cloud_session_id = cloud_id;
    row.file_sha256 = sha;
    MarkUploaded(config_, row);
    PublishUploadState("UPLOADED");
    RCLCPP_INFO(get_logger(), "MCAP upload OK: local=%s cloud=%s file=%s",
                local_id.c_str(), cloud_id.c_str(), mcap_path.c_str());
    return;
  }
  row.cloud_session_id = cloud_id;
  row.file_sha256 = sha;
  row.status = "FAILED_RETRYABLE";
  row.attempt_count = 1;
  UpsertPending(config_, row, error);
  PublishUploadState("UPLOAD_FAILED");
  RCLCPP_ERROR(get_logger(), "MCAP upload pending: %s", error.c_str());
}

void SessionBridgeNode::RetryPendingUploads() {
  std::lock_guard<std::mutex> lock(upload_mutex_);
  if (upload_running_) return;
  upload_running_ = true;
  std::thread([this] {
    for (auto row : LoadPendingRows(config_)) {
      edge_agent_core::Session session;
      session.session_id = row.local_session_id;
      session.operator_name = config_.operator_id;
      session.meta.operator_id = config_.operator_id;
      session.meta.scene = config_.scene_label;
      session.meta.devices.push_back(config_.device_sn);
      session.meta.start_ts_ns = static_cast<uint64_t>(
          std::chrono::system_clock::now().time_since_epoch().count());
      std::string cloud_id;
      std::string sha;
      std::string error;
      PublishUploadState("UPLOADING");
      if (UploadRecord(row.local_session_id, row.cloud_session_id,
                       row.mcap_path, session, &cloud_id, &sha, &error)) {
        row.cloud_session_id = cloud_id;
        row.file_sha256 = sha;
        MarkUploaded(config_, row);
        PublishUploadState("UPLOADED");
        RCLCPP_INFO(get_logger(), "pending upload OK: %s",
                    row.local_session_id.c_str());
      } else {
        row.cloud_session_id = cloud_id;
        row.file_sha256 = sha.empty() ? row.file_sha256 : sha;
        row.status = "FAILED_RETRYABLE";
        row.attempt_count += 1;
        UpsertPending(config_, row, error);
        PublishUploadState("UPLOAD_FAILED");
        RCLCPP_WARN(get_logger(), "pending upload failed: %s", error.c_str());
      }
    }
    std::lock_guard<std::mutex> done_lock(upload_mutex_);
    upload_running_ = false;
  }).detach();
}

}  // namespace cloud_bridge_ros
