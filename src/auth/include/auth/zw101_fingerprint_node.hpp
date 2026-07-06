// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// zw101_fingerprint_node: ZW101 模组 ROS2 服务节点
//   - enroll_fingerprint: 注册指纹到指定 slot_id
//   - delete_fingerprint: 删除 slot_id 范围
//   - search_fingerprint: 1:N 搜索
//   - get_fingerprint_info: 读库信息
// Topic:
//   /fingerprint/state (std_msgs/String): lifecycle
//   /fingerprint/event (std_msgs/String): JSON 事件
#ifndef AUTH__ZW101_FINGERPRINT_NODE_HPP_
#define AUTH__ZW101_FINGERPRINT_NODE_HPP_

#include <memory>
#include <string>

#include <rclcpp/rclcpp.hpp>

#include "auth/operator_store.hpp"
#include "auth/zw101_driver.hpp"
#include "auth/srv/fingerprint_enroll.hpp"
#include "auth/srv/fingerprint_delete.hpp"
#include "auth/srv/fingerprint_search.hpp"
#include "auth/srv/fingerprint_get_info.hpp"

namespace auth {

class Zw101FingerprintNode : public rclcpp::Node {
 public:
  Zw101FingerprintNode(Zw101Driver* drv, OperatorStore* store,
                       const std::string& device, int baud, uint32_t addr,
                       int n_enroll_default, int finger_timeout_sec,
                       int enroll_wait_sec, int search_score_threshold);

  // 暴露给测试 (public for verification)
  void onEnroll(const srv::FingerprintEnrollRequest::SharedPtr req,
                srv::FingerprintEnrollResponse::SharedPtr resp);
  void onDelete(const srv::FingerprintDeleteRequest::SharedPtr req,
                srv::FingerprintDeleteResponse::SharedPtr resp);
  void onSearch(const srv::FingerprintSearchRequest::SharedPtr req,
                srv::FingerprintSearchResponse::SharedPtr resp);
  void onGetInfo(const srv::FingerprintGetInfoRequest::SharedPtr req,
                 srv::FingerprintGetInfoResponse::SharedPtr resp);

 private:
  void publishState(const std::string& s);
  void publishEvent(const std::string& kind, const std::string& detail = "");

  Zw101Driver* drv_;
  OperatorStore* store_;
  int n_enroll_default_;
  int finger_timeout_sec_;
  int enroll_wait_sec_;
  int search_score_threshold_;

  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr state_pub_;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr event_pub_;
  rclcpp::Service<srv::FingerprintEnroll>::SharedPtr enroll_srv_;
  rclcpp::Service<srv::FingerprintDelete>::SharedPtr delete_srv_;
  rclcpp::Service<srv::FingerprintSearch>::SharedPtr search_srv_;
  rclcpp::Service<srv::FingerprintGetInfo>::SharedPtr info_srv_;
};

}  // namespace auth

#endif  // AUTH__ZW101_FINGERPRINT_NODE_HPP_
