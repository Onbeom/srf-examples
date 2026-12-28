# 시험용 가짜 팔: OpenArm 의 launch 에서 창 (RViz) 과 MoveIt 을 뺀 것. 하드웨어는 언제나 가짜다 (고르는 인자가 없다)
# 셸이 무엇이라 하든 도메인 77, 이 컴퓨터 안에서만 돈다 (떠 있는 로봇과 섞이지 않게).   ros2 launch tests/rig.launch.py
import os

import xacro
from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import SetEnvironmentVariable, UnsetEnvironmentVariable
from launch_ros.actions import Node


def generate_launch_description():
    own = {"ROS_DOMAIN_ID": "77", "ROS_AUTOMATIC_DISCOVERY_RANGE": "LOCALHOST"}
    os.environ.update(own)
    os.environ.pop("ROS_STATIC_PEERS", None)
    description = xacro.process_file(
        os.path.join(get_package_share_directory("openarm_description"), "assets/robot/openarm_v1.0/urdf/openarm_v10.urdf.xacro"),
        mappings={"arm_type": "v1.0", "bimanual": "true", "use_fake_hardware": "true", "ros2_control": "true"},
    ).toxml()
    controllers = os.path.join(get_package_share_directory("openarm_bringup"), "config/controllers/openarm_bimanual_moveit_controllers.yaml")
    names = [f"{side}_{kind}_controller" for side in ("left", "right") for kind in ("joint_trajectory", "gripper")]
    return LaunchDescription([
        *[SetEnvironmentVariable(name, value) for name, value in own.items()],
        UnsetEnvironmentVariable("ROS_STATIC_PEERS"),
        Node(package="robot_state_publisher", executable="robot_state_publisher", parameters=[{"robot_description": description}]),
        Node(package="controller_manager", executable="ros2_control_node", parameters=[controllers]),
        Node(package="controller_manager", executable="spawner", arguments=["joint_state_broadcaster", *names, "--param-file", controllers]),
    ])
