// 터틀봇 + 팔 (OpenMANIPULATOR-X): OpenCR (바퀴 · IMU · 팔) + LDS (2D 라이다) + 그리퍼 위 RealSense — 팔을 움직이면 카메라가 따라간다. cartographer 는 scan + points
#include "panels/arm_panel.hpp"
#include "robots/robot.hpp"
#include "srf_simulator/robots/robotis/turtlebot3_manipulation/turtlebot3_manipulation.hpp"

SimRobot make_turtlebot_manipulator(const RobotArgs& a) {
  using Robot = srf_simulator::robots::robotis::TurtleBot3Manipulation;
  SimRobot r;
  auto* robot = static_cast<Robot*>(a.world.add(std::make_unique<Robot>(a.noisy, 42U, std::string(POINTS_MAP_SURFACE_DESCRIPTION_DIR) + "/points_map_surface_description/urdf/turtlebot3_manipulation.urdf"), a.start));
  r.robot = robot;
  r.opencr = std::make_unique<opencr_srf::sim::SimulatedOpenCr>(opencr_srf::sim::SimulatedOpenCrOptions{false, 42U, {}});  // 팔 관절 상태도 OpenCR 로 (→ joint_states)
  lds03_srf::sim::SimulatedLdsOptions lds;
  lds.noisy = false;
  r.lidar = std::make_unique<lds03_srf::sim::SimulatedLds>(lds);
  r.engine.robot_description = read_app_urdf("urdf/turtlebot3_manipulation.urdf");  // 그리퍼 위 카메라를 더한 사본
  r.camera_link = "gripper_camera_optical_frame";
  r.engine.wheel_radius = Robot::kWheelRadius;
  r.engine.wheel_separation = Robot::kWheelSeparation;
  r.joints = [robot] { return robot->joint_positions(); };  // 바퀴 + 팔
  r.ui = [robot](const std::string& name) -> std::unique_ptr<srf_simulator::ISimUiPlugin> { return std::make_unique<ArmPanelPlugin>(*robot, name); };
  return r;
}
