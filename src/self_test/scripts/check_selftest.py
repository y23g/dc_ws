#!/usr/bin/env python3
# Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
"""
等待并验证 self_test_node 的 /diagnostics 结果。
严重失败（ERROR level）存在时退出码为 1，全部通过为 0。
"""
import sys
import rclpy
from rclpy.node import Node
from diagnostic_msgs.msg import DiagnosticArray, DiagnosticStatus


class SelfTestChecker(Node):
    def __init__(self):
        super().__init__('check_selftest')
        self.received = False
        self.has_error = False
        self.has_warn = False
        self.diag_count = 0
        self.all_items = []
        self.sub = self.create_subscription(
            DiagnosticArray, '/diagnostics', self.on_diag, 10)
        # 给 self_test_node 最多 30 秒响应 (启动延迟 3s + 3 项各 1.5s = ~8s, 余量)
        self.timer = self.create_timer(30.0, self.on_timeout)

    def on_diag(self, msg: DiagnosticArray):
        for st in msg.status:
            self.diag_count += 1
            level = st.level
            name = st.name
            message = st.message
            self.all_items.append(f"[{level}] {name}: {message}")
            if level == DiagnosticStatus.OK:
                pass
            elif level == DiagnosticStatus.WARN:
                self.has_warn = True
            else:  # ERROR or STALE
                self.has_error = True
        self.received = True
        # 所有 5 项都收到后立即退出，不等 30 秒超时
        if len(msg.status) >= 5:
            self.print_and_exit()

    def print_and_exit(self):
        if self.has_error:
            print("ERROR: 自检存在严重失败，拒绝继续：", file=sys.stderr)
            for item in self.all_items:
                print("  " + item, file=sys.stderr)
        else:
            print("OK: 自检通过（warn=%d）" % self.has_warn)
            for item in self.all_items:
                print("  " + item)
        self.destroy_timer(self.timer)
        self.get_logger().info("Shutting down")
        rclpy.shutdown()

    def on_timeout(self):
        if not self.received:
            print("ERROR: 自检节点未在 30 秒内发布 /diagnostics", file=sys.stderr)
            self.get_logger().error("Self-test timeout")
        else:
            self.print_and_exit()

    def spin(self):
        rclpy.spin(self)


def main():
    rclpy.init(args=sys.argv)
    checker = SelfTestChecker()
    checker.spin()
    # 根据结果决定退出码
    # 注意：超时或 ERROR 由 timer callback 处理 shutdown，
    # 此处用 has_error 推断（timer 会等 spin 退出）
    return 1 if checker.has_error else 0


if __name__ == '__main__':
    sys.exit(main())
