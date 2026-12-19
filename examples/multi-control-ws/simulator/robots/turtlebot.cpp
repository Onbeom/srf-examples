// 터틀봇 (TurtleBot3 Waffle Pi): OpenCR (바퀴 · IMU) + LDS (2D 라이다 → scan) + 몸 앞 RealSense. cartographer 는 scan + points
#include "hardwares/lds03/simulator_lds.hpp"
#include "hardwares/opencr/simulator_opencr.hpp"
#include "robots/robot.hpp"
#include "srf_simulator/robots/turtlebot/turtlebot.hpp"

SimRobot make_turtlebot(const RobotArgs& a) {
  SimRobot r;
  auto* turtlebot = static_cast<srf_simulator::TurtleBot*>(a.world.add(std::make_unique<srf_simulator::TurtleBot>(a.noisy, 42U), a.start));
  r.robot = turtlebot;
  r.opencr = std::make_unique<SimulatorOpenCr>(*turtlebot);
  r.lidar = std::make_unique<SimulatorLds>(*turtlebot);
  r.engine.robot_description = read_urdf("turtlebot.urdf");
  r.engine.wheel_radius = srf_simulator::TurtleBot::kWheelRadius;
  r.engine.wheel_separation = srf_simulator::TurtleBot::kWheelSeparation;
  r.joints = [turtlebot] { return turtlebot->joint_positions(); };
  r.camera_title = "터틀봇 카메라";
  return r;
}
