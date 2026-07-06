# Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
"""S01 时间同步节点启动文件。"""
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    clock_source = LaunchConfiguration("clock_source")
    return LaunchDescription([
        DeclareLaunchArgument(
            "clock_source", default_value="simulated",
            description="simulated | ptp"),
        Node(
            package="time_sync",
            executable="time_sync_node",
            name="time_sync",
            parameters=[{
                "clock_source": clock_source,
                "master_id": 1,
                "threshold_ns": 1000000,
                "rate_hz": 1.0,
            }],
            output="screen",
        ),
    ])
