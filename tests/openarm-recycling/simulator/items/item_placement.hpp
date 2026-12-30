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

  // 물건이 난간에 걸치지 않게: 안 들어가면 돌리고, 가운데의 y 를 안으로 옮겨 준다. 걸친 것은 벨트가 못 끌고 간다. half: 벨트의 가운데에서 난간까지 (m)
  double between_rails(const Item& item, double y, double half);
  [[nodiscard]] double middle_height(const Item& item) const;                                                               // 바닥에 닿지 않는 가운데의 높이
  [[nodiscard]] srf_simulator::ObjectPose pose(const Item& item, const srf_simulator::render::Vec3& middle) const;  // 가운데가 middle 에 오는 자리 (물건의 원점은 밑면의 가운데)
};

}  // namespace openarm_recycling
