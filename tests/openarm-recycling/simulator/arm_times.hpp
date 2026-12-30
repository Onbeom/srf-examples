#pragma once
// 로봇의 두 팔이 함께 움직이는 시간과, 서 있는 팔마다 그 까닭
#include <array>
#include <map>
#include <string>

#include "engine/picking/robot_picker.hpp"
#include "srf_simulator/robots/arm_robot.hpp"

namespace openarm_recycling {

class ArmTimes {
 public:
  void update(const srf_simulator::robots::ArmRobot& robot, const RobotPicker& picker);  // 걸음마다
  [[nodiscard]] std::string report() const;  // 로봇마다 (영어)

 private:
  struct Robot {
    std::array<long, 4> moving{};  // 둘 다 섬, 앞의 팔만, 뒤의 팔만, 둘 다
    std::map<std::string, std::map<Doing, long>> standing, doing;  // 팔 → 서 있는 까닭, 팔 → 하는 일 (서 있든 가든)
  };
  std::map<std::string, Robot> robots_;
};

}  // namespace openarm_recycling
