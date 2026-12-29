#pragma once
// 한 로봇의 두 팔이 서로 가장 가까웠던 거리. 물리의 형상 (볼록한 껍질이라 진짜보다 크다) 으로 잰다
#include <map>
#include <string>
#include <vector>

#include "srf_simulator/physics.hpp"
#include "srf_simulator/world.hpp"

namespace openarm_recycling {

class ArmGap {
 public:
  void update(const srf_simulator::World& world);  // 시뮬레이션 스레드에서 걸음마다. kEvery 마다 잰다
  [[nodiscard]] std::string report() const;        // 로봇마다 한 줄 (영어)

 private:
  static constexpr double kEvery = 0.05;  // s: 팔은 1 rad/s 로 그동안 몇 cm 간다
  static constexpr double kFar = 0.5;     // m: 이보다 멀면 세지 않는다
  struct Robot {
    std::vector<int> left, right;  // 부딪히는 형상
    double least = kFar;
    int touching = 0;  // 닿아 있던 횟수
  };
  const mjModel* model_ = nullptr;  // 물건이 나올 때마다 새로 만들어진다: 번호를 다시 찾는다
  double next_ = 0.0;
  std::map<std::string, Robot> robots_;
};

}  // namespace openarm_recycling
