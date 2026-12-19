#pragma once
// 시뮬레이터 몸 (진실, MuJoCo 로 컴파일된 것) → URDF 텍스트. 한 번 뽑아 artifacts/urdf/ 에 파일로 두고, 그 뒤로 작업 (엔진 · srf · ROS 2) 쪽은 그 파일을 쓴다.
//   파일은 진실과 따로 고칠 수 있다 — 실제 로봇의 URDF 가 현실과 어긋나듯 (그 차이가 시뮬 ↔ 실기 괴리).
//   몸 → link, 관절 → joint (hinge = revolute/continuous, slide = prismatic, 없으면 fixed), 관성 → inertial, 형상 → visual (+ 부딪히면 collision).
//   캡슐은 URDF 에 없어 원기둥 + 양끝 구로 쓴다. 카메라 사이트 → <이름>_link (x 앞 · z 위) + <이름>_optical_frame (z 앞 · x 오른쪽 · y 아래).
//   손가락 b 는 손가락 a 를 따라가는 mimic. 뿌리는 base_footprint (바닥) → base_link.
#include <string>

#include "srf_simulator/physics.hpp"

namespace scenario {

// root_body = 로봇 뿌리 몸 이름 (자유 관절이 달린 것). 그 아래 몸만 쓴다
std::string export_urdf(const mjModel* model, const std::string& root_body, const std::string& robot_name);

}  // namespace scenario
