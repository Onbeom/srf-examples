#pragma once
// 벨트 위에 보이는 물건 하나. 어디서 알았나 (시뮬레이터 · 카메라) 는 ItemSource 가 숨긴다
#include <array>
#include <string>

#include "srf_engine/msgs.hpp"

namespace openarm_recycling {

struct BeltItem {
  std::string name;
  std::string kind;                    // 검출기의 종류 (configs/items.yaml 의 kinds)
  srf_engine::msgs::Transform center;  // 가운데의 월드 자리
  std::array<double, 3> size{};        // 제 축으로 (m)
  bool round = false;                  // 제 z 축 둘레로 둥글다
  srf_engine::msgs::Vector3 velocity;  // m/s
  double time = 0.0;                   // s: 이 자리에 있던 때 (App 의 시계)
};

}  // namespace openarm_recycling
