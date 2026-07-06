// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 操作员库 (A02): 操作员记录 CRUD + 多维查找。
// 注: 持久化此处用 CSV; 生产环境换 SQLite 后端 (接口不变)。
#ifndef AUTH__OPERATOR_STORE_HPP_
#define AUTH__OPERATOR_STORE_HPP_

#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace auth {

struct Operator {
  std::string operator_id;
  std::string name;
  std::string role;
  std::string fp_template_id;  ///< 指纹模板 ID (IF-28 同步)
  std::string badge_id;        ///< 工牌二维码/NFC ID
};

class OperatorStore {
 public:
  void upsert(const Operator& op);
  bool remove(const std::string& operator_id);

  std::optional<Operator> by_id(const std::string& operator_id) const;
  std::optional<Operator> by_fp(const std::string& fp_template_id) const;
  std::optional<Operator> by_badge(const std::string& badge_id) const;

  /// 按姓名排序 (5 键上下选人用)。
  std::vector<Operator> list_sorted_by_name() const;
  size_t size() const { return ops_.size(); }

  bool save_csv(const std::string& path) const;
  bool load_csv(const std::string& path);

 private:
  std::unordered_map<std::string, Operator> ops_;  // operator_id → Operator
};

}  // namespace auth

#endif  // AUTH__OPERATOR_STORE_HPP_
