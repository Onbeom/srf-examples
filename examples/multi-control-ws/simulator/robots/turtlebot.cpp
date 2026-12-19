// 터틀봇 (TurtleBot3 Waffle Pi): OpenCR (바퀴 · IMU) + LDS (2D 라이다 → scan) + 몸 앞 RealSense. cartographer 는 scan + points
//   몸 (srf_simulator::TurtleBot) 이 바퀴 미끄러짐 · IMU · 라이다 잡음을 낸다 — 장치 시뮬은 잡음을 끈다 (두 번 넣지 않게)
#include "robots/robot.hpp"
#include "srf_simulator/robots/turtlebot/turtlebot.hpp"

SimRobot make_turtlebot(const RobotArgs& a) {
  SimRobot r;
  auto* turtlebot = static_cast<srf_simulator::TurtleBot*>(a.world.add(std::make_unique<srf_simulator::TurtleBot>(a.noisy, 42U), a.start));
  r.robot = turtlebot;
  r.opencr = std::make_unique<opencr_srf::sim::SimulatedOpenCr>(opencr_srf::sim::SimulatedOpenCrOptions{false, 42U, {}});
  lds03_srf::sim::SimulatedLdsOptions lds;
  lds.noisy = false;
  r.lidar = std::make_unique<lds03_srf::sim::SimulatedLds>(lds);
  r.engine.robot_description = read_urdf("turtlebot.urdf");
  r.engine.wheel_radius = srf_simulator::TurtleBot::kWheelRadius;
  r.engine.wheel_separation = srf_simulator::TurtleBot::kWheelSeparation;
  r.joints = [turtlebot] { return turtlebot->joint_positions(); };
  return r;
}
