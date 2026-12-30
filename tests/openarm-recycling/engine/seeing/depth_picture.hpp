#pragma once
// 깊이 카메라의 그림 한 장과 찍힌 때 · 찍은 자리
#include <cstdint>
#include <vector>

#include "srf_engine/msgs.hpp"

namespace openarm_recycling {

struct DepthPicture {
  int width = 0, height = 0;
  double fx = 0.0, fy = 0.0, cx = 0.0, cy = 0.0;   // px
  std::vector<std::uint16_t> mm;                   // 줄마다 왼쪽부터. 0: 모른다
  srf_engine::msgs::Transform world_from_optical;  // z 앞 · x 오른쪽 · y 아래
  srf_engine::msgs::Transform hand;                // 그때의 손끝 (월드)
  double time = 0.0;                               // s: 찍힌 때 (App 의 시계)
};

}  // namespace openarm_recycling
