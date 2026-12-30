#pragma once
// 무른 판 (비닐 · 종이) 을 그러모으는 식: 좁아진 만큼 주름이 솟는다 (판의 길이는 거의 그대로). 값은 설정의 items/shapes/crumple
#include "dice.hpp"
#include "items/shapes/wrinkles.hpp"
#include "srf_simulator/mesh/mesh.hpp"

namespace openarm_recycling {

class Gather {
 public:
  Gather(const srf_engine::Json& values, double wide, Dice& dice);  // wide: 판의 좁은 쪽 (m)
  srf_simulator::Vec3f operator()(srf_simulator::Vec3f p) const;

 private:
  Wrinkles up_, aside_;
  double way_, along_, across_;  // 더 모은 쪽 (rad) · 그쪽과 그 옆쪽에 남은 길이의 몫
  double high_;                  // m: 주름의 높이 (반)
};

}  // namespace openarm_recycling
