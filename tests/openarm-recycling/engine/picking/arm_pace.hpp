#pragma once
// 팔의 빠르기: 빈손과 쥔 손. configs/line.yaml 의 pace
#include "engine/picking/pace.hpp"

namespace openarm_recycling {

struct ArmPace {
  Pace empty, holding;
  double following = 0.9;  // rad/s: 벨트의 물건과 함께 가며 내려가 쥐고 드는 동안
  [[nodiscard]] double most() const { return 1.125 * empty.speed; }  // rad/s: 처짐을 고치느라 더 빨라져도 되는 데까지
};

}  // namespace openarm_recycling
