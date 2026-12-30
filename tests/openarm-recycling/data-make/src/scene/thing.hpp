#pragma once
// 벨트 위에 자리 잡은 물건의 정답
#include <cmath>
#include <string>

#include "srf_simulator/render/scene_renderer.hpp"

namespace openarm_recycling::data_make {

struct Thing {
  int id = -1;  // 그림의 번호 버퍼에서
  std::string kind, variant;
  bool crushed = false;
  srf_simulator::render::Vec3 center, axis;  // 가운데 · 긴 축 (밑 → 위)
  double height = 0.0, radius = 0.0;
  [[nodiscard]] bool lying() const { return std::abs(axis.z) < 0.7; }
  [[nodiscard]] bool longish() const { return height > 2.3 * radius; }  // 긴 축이라 부를 것이 있다: 납작하게 눌린 캔 · 봉지 · 네모난 상자는 없다
};

}  // namespace openarm_recycling::data_make
