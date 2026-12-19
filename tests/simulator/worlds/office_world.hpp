#pragma once
// 사무실 월드 30 × 18 m (x -1 ~ 29, y -1 ~ 17). MazeWorld · RoomWorld 처럼 World 를 상속해 생성자에서 장면을 채운다.
//   tests/rgbd-slam/simulator/world/scene.hpp 의 make_office 와 같은 배치: 가운데 복도 (y 7 ~ 9) · 남쪽 열린 사무 공간과 회의실 둘 · 북쪽 방 넷.
//   모든 것은 objects/ 의 오브젝트 (WorldObject) 다 — 물리 (MuJoCo) 를 켜고 놓는다. 문은 폭 1.2 m 로 벽을 비운 자리 (경첩 문짝은 아직 없다).
#include "srf_simulator/world.hpp"

namespace scenario {

class OfficeWorld final : public srf_simulator::World {
 public:
  OfficeWorld();
};

}  // namespace scenario
