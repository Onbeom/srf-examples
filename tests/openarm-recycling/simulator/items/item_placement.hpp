#pragma once
// 물건을 벨트에 내려놓는 자세: 세워서 · 눕혀서 · 비스듬히
#include "items/item.hpp"
#include "srf_simulator/render/scene_renderer.hpp"

namespace openarm_recycling {

struct ItemPlacement {
  static constexpr double kStanding = 0.0, kLying = 1.5708;  // rad: tip

  static double lying(const Item& item) { return item.height < item.radius ? kStanding : kLying; }  // 얇은 것 (봉지 · 접시) 은 세워 두면 이미 누운 것이다: 모로 놓으면 날로 선다

  double tip = kStanding;  // 눕히는 각
  double roll = 0.0;       // 먼저 물건의 축 둘레로
  double yaw = 0.0;        // 마지막에 세로축 둘레로

  [[nodiscard]] double across(const Item& item) const;  // m: 이렇게 놓인 물건이 벨트의 폭 (y) 에서 차지하는 길이
  // 난간에 걸쳐 끼지 않게: 난간 사이 (2 × half) 보다 넓으면 벨트를 따라 길게 돌리고, 돌린 것과 얇은 것은 y 를 안쪽으로 당긴다. 어떻게 돌려도 넓으면 false
  bool fit(const Item& item, double half, double& y);
  [[nodiscard]] double middle_height(const Item& item) const;                                                               // 바닥에 닿지 않는 가운데의 높이
  [[nodiscard]] srf_simulator::ObjectPose pose(const Item& item, const srf_simulator::render::Vec3& middle) const;  // 가운데가 middle 에 오는 자리 (물건의 원점은 밑면의 가운데)
};

}  // namespace openarm_recycling
