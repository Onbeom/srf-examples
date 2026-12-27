#pragma once
// 이 시나리오의 팔 도구: UR 팔 (srf-simulator universal_robots) 의 플랜지에 붙이는 2손가락 그리퍼 + 그리퍼 위 브래킷의 깊이 카메라.
//   카메라는 손가락 · 손바닥이 시야 (세로 화각) 밖으로 나가게 바깥으로 기울인다 — 사람이 제 입을 못 보면서도 물고 집듯이.
#include <string>

#include "srf_simulator/robots/robot_builder.hpp"

namespace scenario {

using srf_simulator::robots::Look;
using srf_simulator::robots::Motor;
using srf_simulator::robots::Quat;
using srf_simulator::robots::RobotBuilder;
using srf_simulator::robots::Vec3;

struct ArmToolSpec {
  // 그리퍼: 하우징 반지름 · 길이, 손가락 길이 · 한쪽 행정
  double gripper_radius, gripper_length, finger_length, finger_stroke;
  // 카메라 (상자 반크기: 깊이 · 가로 · 세로) 와 세로 화각 (도)
  Vec3 camera_half;
  double camera_vertical_fov_deg;

  static ArmToolSpec robotiq_2f85_d435();  // 큰 팔 (UR5e): Robotiq 2F-85 급 그리퍼 + RealSense D435 급 카메라
  static ArmToolSpec small_d405();         // 작은 팔 (UR3e): 작은 그리퍼 + RealSense D405 급 카메라
};

// 만든 도구의 이름들: 그리퍼 관절 (손가락 a · b 는 이름 + "_a" / "_b") · 카메라 사이트 · 손가락 끝 사이트 둘
struct ArmTool {
  std::string gripper, camera, tip_a, tip_b;
  double camera_tilt_deg = 0.0;  // 손가락이 안 보이게 바깥으로 기울인 각
};

// flange = 팔의 도구 플랜지 몸 (z = 밖으로), k = 크기 비 (UR5e = 1, UrArmSpec::scale)
ArmTool build_arm_tool(RobotBuilder& builder, mjsBody* flange, const std::string& prefix, const ArmToolSpec& spec, double k);

}  // namespace scenario
