#pragma once
// 6축 산업용 팔 (Universal Robots 구조: shoulder_pan · shoulder_lift · elbow · wrist_1 · wrist_2 · wrist_3) + 끝에 2손가락 그리퍼 + 그리퍼 위 깊이 카메라.
//   링크 구조는 실제 로봇을 1:1 로 따른다 — UR5e: MuJoCo Menagerie universal_robots_ur5e/ur5e.xml 의 몸 위치 · 회전 · 관절 축 · 관성 · 충돌 형상 (수치만, 메시는 안 씀).
//   UR3e: Universal Robots 공식 DH 값 (d1 · a2 · a3 · d4 · d5 · d6) 과 링크 질량. 어깨 · 팔꿈치 옆 오프셋 (d4 를 세 조각으로 나눈 것) 과 형상 반지름은 UR5e 비율로 어림했다.
//   카메라는 그리퍼 위 브래킷에 달고, 손가락 · 손바닥이 시야 (세로 화각) 밖으로 나가게 바깥으로 기울인다 — 사람이 제 입을 못 보면서도 물고 집듯이.
#include <string>
#include <vector>

#include "robot/mobile_manipulator/robot_builder.hpp"

namespace scenario {

struct UrArmSpec {
  const char* model;
  // 링크 (m): 어깨 높이 · 어깨 옆 · 위팔 · 팔꿈치 옆 (−) · 아래팔 · 손목1 옆 · 손목2 길이 · 플랜지까지
  double d1, shoulder_y, a2, forearm_y, a3, wrist1_y, d5, d6;
  // 질량 (kg): 받침 · 어깨 · 위팔 · 아래팔 · 손목1 · 손목2 · 손목3
  double m_base, m_shoulder, m_upper, m_fore, m_wrist1, m_wrist2, m_wrist3;
  // 형상 반지름 (m): 어깨 하우징 · 위팔 관 · 팔꿈치 하우징 · 아래팔 관 · 손목
  double r_shoulder, r_upper, r_elbow, r_fore, r_wrist;
  Motor big_joint, wrist_joint;  // 어깨 · 팔꿈치 / 손목 셋
  double armature;
  // 그리퍼: 하우징 반지름 · 길이, 손가락 길이 · 한쪽 행정
  double gripper_radius, gripper_length, finger_length, finger_stroke;
  // 카메라 (상자 반크기: 깊이 · 가로 · 세로) 와 세로 화각 (도)
  Vec3 camera_half;
  double camera_vertical_fov_deg;

  static UrArmSpec ur5e();  // 큰 팔 (도달 0.85 m) + Robotiq 2F-85 급 그리퍼 + RealSense D435 급 카메라
  static UrArmSpec ur3e();  // 작은 팔 (도달 0.5 m) + 작은 그리퍼 + RealSense D405 급 카메라
};

// 만든 팔의 이름들: 관절 6 (어깨 → 손목 순) · 그리퍼 관절 (손가락 a · b 는 이름 + "_a" / "_b") · 카메라 사이트 · 손가락 끝 사이트 둘
struct UrArm {
  std::vector<std::string> joints;
  std::string gripper, camera, tip_a, tip_b;
  double camera_tilt_deg = 0.0;  // 손가락이 안 보이게 바깥으로 기울인 각
};

// mount 몸에 pos · quat 자리로 받침을 놓고 팔을 쌓는다. 이름은 모두 prefix 로 시작 (예: "arm_shoulder_pan")
UrArm build_ur_arm(RobotBuilder& builder, mjsBody* mount, const std::string& prefix, const UrArmSpec& spec, Vec3 pos, Quat quat = {1, 0, 0, 0});

// 관절 이름 (prefix 없이) 의 한계 (rad): UR 은 ±2π, 팔꿈치만 ±π
void ur_joint_range(const std::string& joint, double& lower, double& upper);

}  // namespace scenario
