"""cloud_bridge.launch.py — 拉起 3 个 ROS2 桥接节点

注意: ros2 launch 命令在 ROS2 Jazzy 不存在, 此文件用于 ros2 composition 或
ros2 run 直接调.

用法 (板子):
    # 选项 A: 一键启动 3 个 node (使用默认 jeecgboot_url)
    nohup bash scripts/board_bringup.sh &

    # 选项 B: 用 ros2 run 单独启动 (覆盖参数)
    source /home/rpdzkj/zing1_ws/install/setup.bash
    ros2 run cloud_bridge_ros heartbeat_bridge_node --ros-args \\
        -p jeecgboot_url:=https://192.168.1.50:8443 \\
        -p device_sn:=spacebox_001 \\
        -p device_secret:=test_secret
"""
from launch import LaunchDescription
from launch_ros.actions import Node


def generate_launch_description():
    common = {
        # 默认值: 实际板端运行时由 ros2 run --ros-args -p 覆盖
        'jeecgboot_url': 'https://192.168.1.50:8443',
        'cert_path': '/var/lib/zing1/certs/device.crt',
        'key_path': '/var/lib/zing1/certs/device.key',
        'jwt_cache_path': '/var/lib/zing1/jwt_cache.json',
    }

    return LaunchDescription([
        Node(
            package='cloud_bridge_ros', executable='heartbeat_bridge_node',
            name='heartbeat_bridge_node', output='screen',
            parameters=[common]
        ),
        Node(
            package='cloud_bridge_ros', executable='session_bridge_node',
            name='session_bridge_node', output='screen',
            parameters=[common]
        ),
        Node(
            package='cloud_bridge_ros', executable='alert_bridge_node',
            name='alert_bridge_node', output='screen',
            parameters=[common]
        ),
    ])
