# Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
"""A04 指纹录入节点启动文件。"""
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    device = LaunchConfiguration("device")
    baud = LaunchConfiguration("baud")
    return LaunchDescription([
        DeclareLaunchArgument("device", default_value="/dev/ttyUSB0",
                              description="CP2102 USB 转串口设备"),
        DeclareLaunchArgument("baud", default_value="57600",
                              description="波特率 (9600-115200)"),
        Node(
            package="auth",
            executable="zw101_fingerprint_node",
            name="zw101_fingerprint",
            parameters=[{
                "device": device,
                "baud": baud,
                "address": 0xFFFFFFFF,
                "n_enroll_default": 2,
                "finger_timeout_sec": 5,
                "enroll_wait_sec": 30,
                "search_score_threshold": 50,
            }],
            output="screen",
        ),
    ])
