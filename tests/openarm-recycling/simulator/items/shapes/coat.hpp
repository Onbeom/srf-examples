#pragma once
// 겉의 색과 재질 한 벌
#include <array>

#include "srf_simulator/objects/solid/solid_part.hpp"

namespace openarm_recycling {

struct Coat {
  std::array<double, 3> color{1.0, 1.0, 1.0};
  srf_simulator::Surface surface;
  bool printed = false;  // 지어낸 겉그림 한 장: 물건을 한 번 덮는다. 아니면 surface.size 마다 되풀이하는 재질

  [[nodiscard]] srf_simulator::Surface over(double extent) const {  // 그림 자리가 m 인 메시에: 가장 긴 변 extent 를 그림 한 장이 덮는다
    auto out = surface;
    if (printed) out.size = extent;
    return out;
  }
};

}  // namespace openarm_recycling
