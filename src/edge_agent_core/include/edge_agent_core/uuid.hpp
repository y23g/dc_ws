// Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
// 轻量 UUID4 生成 (S02.2; 本地创建会话 IF-09, 无需联网)。
#ifndef EDGE_AGENT_CORE__UUID_HPP_
#define EDGE_AGENT_CORE__UUID_HPP_

#include <string>

namespace edge_agent_core {

/// 生成 RFC 4122 version-4 (随机) UUID 字符串, 形如
/// "xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx"。
std::string generate_uuid4();

}  // namespace edge_agent_core

#endif  // EDGE_AGENT_CORE__UUID_HPP_
