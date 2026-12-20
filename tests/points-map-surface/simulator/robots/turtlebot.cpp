// 터틀봇 (TurtleBot3 Waffle Pi): OpenCR (바퀴 · IMU) + LDS (2D 라이다 → scan) + 몸 앞 RealSense. cartographer 는 scan + points
#include "hardwares/lds03/simulator_lds.hpp"
#include "hardwares/opencr/simulator_opencr.hpp"
#include "robots/robot.hpp"
#include "srf_simulator/robots/robotis/turtlebot3_waffle_pi/turtlebot3_waffle_pi.hpp"

SimRobot make_turtlebot(const RobotArgs& a) {
  SimRobot r;
  auto* turtlebot = static_cast<srf_simulator::robots::robotis::TurtleBot3WafflePi*>(a.world.add(std::make_unique<srf_simulator::robots::robotis::TurtleBot3WafflePi>(a.noisy, 42U), a.start));
  r.robot = turtlebot;
  r.opencr = std::make_unique<SimulatorOpenCr>(*turtlebot);
  r.lidar = std::make_unique<SimulatorLds>(*turtlebot);
  r.engine.robot_description = srf_simulator::robots::robot_description("robotis/turtlebot3_description/urdf/turtlebot3_waffle_pi.urdf");
  r.engine.wheel_radius = srf_simulator::robots::robotis::TurtleBot3WafflePi::kWheelRadius;
  r.engine.wheel_separation = srf_simulator::robots::robotis::TurtleBot3WafflePi::kWheelSeparation;
  r.joints = [turtlebot] { return turtlebot->joint_positions(); };
  r.camera_title = "터틀봇 카메라";
  return r;
}
