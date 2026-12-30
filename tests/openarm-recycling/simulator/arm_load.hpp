#pragma once
// 팔의 모터가 힘의 한계에 얼마나 가까이 가나. 손가락은 빼고: 쥐는 힘은 늘 크다
#include <map>
#include <string>

#include "srf_simulator/robots/arm_robot.hpp"

namespace openarm_recycling {

class ArmLoad {
 public:
  void update(const srf_simulator::robots::ArmRobot& robot, const std::map<std::string, double>& most);  // 걸음마다. most: 관절 → 한계 (N·m)
  [[nodiscard]] std::string report() const;  // 로봇마다 한 줄 (영어)

 private:
  static constexpr double kHigh = 0.8;
  struct Robot {
    double highest = 0.0;  // 한계에 대한 몫
    std::string joint;
    long steps = 0, high = 0;  // high: kHigh 를 넘은 관절이 있던 걸음
  };
  std::map<std::string, Robot> robots_;
};

}  // namespace openarm_recycling
