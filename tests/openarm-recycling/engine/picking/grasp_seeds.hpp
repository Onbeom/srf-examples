#pragma once
// 벨트 위의 자리마다 손이 닿는 방향과 그 자세: 한 번 찾아 두고 IK 를 거기서 시작한다. 안 닿는 곳을 되풀이해 찾느라 물건을 보내지 않게
#include <array>
#include <optional>
#include <vector>

#include "engine/planning/arm_model.hpp"

namespace openarm_recycling {

class GraspSeeds {
 public:
  struct Lean {
    double tilt;   // rad: 0 = 똑바로 아래
    bool outward;  // 손끝이 로봇의 앞이 아니라 이 팔의 바깥쪽으로 기운다
  };
  static constexpr std::array<Lean, 6> kLeans{{{0.0, false}, {0.35, false}, {0.35, true}, {0.7, false}, {0.7, true}, {1.0, false}}};  // 덜 기운 것부터

  // x: [부터, 까지] (월드), top: 벨트의 윗면, wait: 기다리는 자세 (여기서 가까운 해를 먼저)
  GraspSeeds(const ArmModel& arm, const srf_manipulation::PlanningScene& scene, std::array<double, 2> x, double top, const srf_manipulation::Joints& wait);
  // 가장 가까운 자리의 자세. 없으면 nullptr. lean: kLeans 의 번호
  [[nodiscard]] const srf_manipulation::Joints* near(double x, double y, double z, double closing, std::size_t lean) const;

 private:
  static constexpr double kStep = 0.04;  // m
  static constexpr double kReach = 0.16; // m: 벨트의 가운데에서 옆으로
  static constexpr std::array<double, 3> kHeights{0.03, 0.08, 0.14};
  static constexpr int kClosings = 12;   // 한 바퀴에
  [[nodiscard]] std::size_t index(int x, int y, std::size_t z, int closing, std::size_t lean) const;

  double from_, top_;
  int across_, along_;
  std::vector<std::optional<srf_manipulation::Joints>> cells_;
};

}  // namespace openarm_recycling
