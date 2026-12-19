#include "robot/mobile_manipulator/ur_arm.hpp"

#include <algorithm>
#include <cmath>

namespace scenario {

namespace {

constexpr double kPi = 3.14159265358979323846;
const Quat kAlongY{1, 1, 0, 0};       // 형상 축 z → y (관절 하우징이 관절 축을 따라 눕는다)
const Quat kTurnY{1, 0, 1, 0};        // 몸 회전: y 둘레 90° (Menagerie 의 quat="1 0 1 0")
const Quat kTool{-1, 1, 0, 0};        // 플랜지 자리 (Menagerie attachment_site): 도구 z = 손목3 의 y

// 실제 UR 겉모습: 링크 관은 밝은 은회색 (금속), 관절 하우징은 짙은 회색, 하우징 가운데 파란 띠
const Look kLink{{0.86, 0.87, 0.89}, "brushed_metal", 0.25, 0.55};
const Look kJoint{{0.30, 0.30, 0.31}, "plastic", 0.2, 0.35};
const Look kBlue{{0.49, 0.678, 0.80}, "plastic", 0.2, 0.5};
const Look kGraphite{{0.17, 0.17, 0.19}, "plastic", 0.15, 0.3};
const Look kRubber{{0.9, 0.9, 0.9}, "rubber", 0.05, 0.05};
const Look kCamera{{0.7, 0.7, 0.72}, "plastic_2", 0.08, 0.6};
const Look kLens{{0.3, 0.3, 0.35}, "plastic_2", 0.05, 0.9};

// 막대 관성 (질량 m, 길이 L, 반지름 r, 축 z)
Vec3 rod(double m, double length, double r) {
  const double side = m * (3.0 * r * r + length * length) / 12.0;
  return {side, side, m * r * r / 2.0};
}

// 관절 하우징 (캡슐, 관절 축 방향) + 가운데 파란 띠 (장식)
void housing(RobotBuilder& b, mjsBody* body, const std::string& name, double r, double half, Vec3 pos, Quat quat) {
  b.geom(body, name, mjGEOM_CAPSULE, {r, half, 0}, pos, quat, -1.0, kJoint);
  b.geom(body, name + "_band", mjGEOM_CYLINDER, {r * 1.03, std::min(0.012, half * 0.3), 0}, pos, quat, -1.0, kBlue, false);
}

}  // namespace

UrArmSpec UrArmSpec::ur5e() {
  UrArmSpec s{};
  s.model = "UR5e";
  s.d1 = 0.163, s.shoulder_y = 0.138, s.a2 = 0.425, s.forearm_y = -0.131, s.a3 = 0.392, s.wrist1_y = 0.127, s.d5 = 0.1, s.d6 = 0.1;
  s.m_base = 4.0, s.m_shoulder = 3.7, s.m_upper = 8.393, s.m_fore = 2.275, s.m_wrist1 = 1.219, s.m_wrist2 = 1.219, s.m_wrist3 = 0.1889;
  s.r_shoulder = 0.06, s.r_upper = 0.05, s.r_elbow = 0.055, s.r_fore = 0.038, s.r_wrist = 0.04;
  s.big_joint = {2000, 400, 150}, s.wrist_joint = {500, 100, 28}, s.armature = 0.1;  // Menagerie size3 · size1
  s.gripper_radius = 0.042, s.gripper_length = 0.075, s.finger_length = 0.06, s.finger_stroke = 0.0425;
  s.camera_half = {0.0125, 0.045, 0.0125}, s.camera_vertical_fov_deg = 58.0;  // D435 깊이 세로 화각
  return s;
}

UrArmSpec UrArmSpec::ur3e() {
  UrArmSpec s{};
  s.model = "UR3e";
  s.d1 = 0.15185, s.a2 = 0.24355, s.a3 = 0.2132, s.d5 = 0.08535, s.d6 = 0.0921;
  s.shoulder_y = 0.12, s.forearm_y = -0.093, s.wrist1_y = 0.104;  // 합 = d4 0.13105 (나눈 비율은 어림)
  s.m_base = 1.0, s.m_shoulder = 1.98, s.m_upper = 3.4445, s.m_fore = 1.437, s.m_wrist1 = 0.871, s.m_wrist2 = 0.805, s.m_wrist3 = 0.261;
  s.r_shoulder = 0.045, s.r_upper = 0.037, s.r_elbow = 0.041, s.r_fore = 0.029, s.r_wrist = 0.032;
  s.big_joint = {800, 160, 56}, s.wrist_joint = {200, 40, 12}, s.armature = 0.05;  // UR3e 관절 토크 56 · 12 N·m
  s.gripper_radius = 0.03, s.gripper_length = 0.055, s.finger_length = 0.045, s.finger_stroke = 0.025;
  s.camera_half = {0.0115, 0.021, 0.021}, s.camera_vertical_fov_deg = 58.0;  // D405 세로 화각
  return s;
}

void ur_joint_range(const std::string& joint, double& lower, double& upper) {
  const double limit = joint == "elbow" ? kPi : 2.0 * kPi;
  lower = -limit, upper = limit;
}

UrArm build_ur_arm(RobotBuilder& b, mjsBody* mount, const std::string& p, const UrArmSpec& s, Vec3 pos, Quat quat) {
  UrArm arm;
  const auto joint = [&](mjsBody* body, const char* name, Vec3 axis, const Motor& motor) {
    double lower = 0, upper = 0;
    ur_joint_range(name, lower, upper);
    b.hinge(body, p + name, axis, lower, upper, s.armature, motor);
    arm.joints.push_back(p + name);
  };
  const double k = s.r_shoulder / 0.06;  // 형상 크기 비 (UR5e = 1)

  // 받침 (base) → 어깨 (shoulder_pan, z)
  mjsBody* base = b.body(mount, p + "base", pos, quat);
  b.inertial(base, s.m_base, {0, 0, 0}, rod(s.m_base, 0.09 * k, 0.075 * k));
  b.geom(base, p + "base_cyl", mjGEOM_CYLINDER, {0.075 * k, 0.045 * k, 0}, {0, 0, 0.045 * k}, {1, 0, 0, 0}, -1.0, kJoint);
  b.geom(base, p + "base_band", mjGEOM_CYLINDER, {0.0765 * k, 0.008 * k, 0}, {0, 0, 0.08 * k}, {1, 0, 0, 0}, -1.0, kBlue, false);
  mjsBody* shoulder = b.body(base, p + "shoulder_link", {0, 0, s.d1});
  b.inertial(shoulder, s.m_shoulder, {0, 0, 0}, rod(s.m_shoulder, 0.12 * k, s.r_shoulder));
  joint(shoulder, "shoulder_pan", {0, 0, 1}, s.big_joint);
  housing(b, shoulder, p + "shoulder_housing", s.r_shoulder, 0.06 * k, {0, 0, -0.04 * k}, {1, 0, 0, 0});

  // 위팔 (shoulder_lift, y) — 관절 하우징 + 관
  mjsBody* upper = b.body(shoulder, p + "upper_arm_link", {0, s.shoulder_y, 0}, kTurnY);
  b.inertial(upper, s.m_upper, {0, 0, s.a2 / 2.0}, rod(s.m_upper, s.a2, s.r_upper));
  joint(upper, "shoulder_lift", {0, 1, 0}, s.big_joint);
  housing(b, upper, p + "lift_housing", s.r_shoulder, 0.06 * k, {0, -0.04 * k, 0}, kAlongY);
  b.geom(upper, p + "upper_tube", mjGEOM_CAPSULE, {s.r_upper, s.a2 / 2.0 - 0.0125 * k, 0}, {0, 0, s.a2 / 2.0}, {1, 0, 0, 0}, -1.0, kLink);

  // 아래팔 (elbow, y)
  mjsBody* fore = b.body(upper, p + "forearm_link", {0, s.forearm_y, s.a2});
  b.inertial(fore, s.m_fore, {0, 0, s.a3 / 2.0}, rod(s.m_fore, s.a3, s.r_fore));
  joint(fore, "elbow", {0, 1, 0}, s.big_joint);
  housing(b, fore, p + "elbow_housing", s.r_elbow, 0.06 * k, {0, 0.08 * k, 0}, kAlongY);
  b.geom(fore, p + "fore_tube", mjGEOM_CAPSULE, {s.r_fore, s.a3 / 2.0 - 0.006 * k, 0}, {0, 0, s.a3 / 2.0}, {1, 0, 0, 0}, -1.0, kLink);

  // 손목 1 (y) · 2 (z) · 3 (y)
  mjsBody* w1 = b.body(fore, p + "wrist_1_link", {0, 0, s.a3}, kTurnY);
  b.inertial(w1, s.m_wrist1, {0, s.wrist1_y, 0}, rod(s.m_wrist1, 0.12 * k, s.r_wrist));
  joint(w1, "wrist_1", {0, 1, 0}, s.wrist_joint);
  housing(b, w1, p + "wrist_1_housing", s.r_wrist, 0.07 * k, {0, 0.05 * k, 0}, kAlongY);
  mjsBody* w2 = b.body(w1, p + "wrist_2_link", {0, s.wrist1_y, 0});
  b.inertial(w2, s.m_wrist2, {0, 0, s.d5}, rod(s.m_wrist2, 0.12 * k, s.r_wrist));
  joint(w2, "wrist_2", {0, 0, 1}, s.wrist_joint);
  housing(b, w2, p + "wrist_2_housing", s.r_wrist, 0.06 * k, {0, 0, 0.04 * k}, {1, 0, 0, 0});
  b.geom(w2, p + "wrist_2_side", mjGEOM_CAPSULE, {s.r_wrist, 0.04 * k, 0}, {0, 0.02 * k, s.d5}, kAlongY, -1.0, kJoint);
  mjsBody* w3 = b.body(w2, p + "wrist_3_link", {0, 0, s.d5});
  b.inertial(w3, s.m_wrist3, {0, s.d6 * 0.77, 0}, rod(s.m_wrist3, 0.04 * k, s.r_wrist));
  joint(w3, "wrist_3", {0, 1, 0}, s.wrist_joint);
  b.geom(w3, p + "flange", mjGEOM_CYLINDER, {s.r_wrist, 0.02 * k, 0}, {0, s.d6 - 0.02 * k, 0}, kAlongY, -1.0, kLink);

  // 도구 자리 (플랜지 면, z = 밖으로)
  mjsBody* tool = b.body(w3, p + "tool", {0, s.d6, 0}, kTool);
  b.inertial(tool, 0.9 * k * k * k, {0, 0, s.gripper_length / 2.0}, rod(0.9 * k * k * k, s.gripper_length, s.gripper_radius));  // 그리퍼 · 카메라 (2F-85 0.9 kg 급)

  // 그리퍼: 하우징 (원기둥) + 손바닥 판 + 손가락 둘 (y 로 미끄러짐, 안쪽 고무 패드)
  const double gr = s.gripper_radius, gl = s.gripper_length, fl = s.finger_length;
  b.geom(tool, p + "gripper_body", mjGEOM_CYLINDER, {gr, gl / 2.0, 0}, {0, 0, gl / 2.0}, {1, 0, 0, 0}, 0.6 * k, kGraphite);
  b.geom(tool, p + "gripper_palm", mjGEOM_BOX, {gr * 0.55, gr * 1.15, 0.008 * k}, {0, 0, gl + 0.008 * k}, {1, 0, 0, 0}, 0.1 * k, kGraphite);
  const Motor finger_motor{400.0 * k, 20.0 * k, 40.0 * k};
  arm.gripper = p + "gripper";
  const double finger_half_x = 0.011 * k;
  for (const double sign : {1.0, -1.0}) {
    const std::string name = arm.gripper + (sign > 0 ? "_a" : "_b");
    mjsBody* finger = b.body(tool, name + "_link", {0, sign * 0.008 * k, gl + 0.016 * k});
    b.slide(finger, name, {0, sign, 0}, 0.0, s.finger_stroke, finger_motor);
    b.geom(finger, name + "_geom", mjGEOM_BOX, {finger_half_x, 0.006 * k, fl / 2.0}, {0, 0, fl / 2.0}, {1, 0, 0, 0}, 0.08 * k, kGraphite);
    mjsGeom* pad = b.geom(finger, name + "_pad", mjGEOM_BOX, {finger_half_x * 0.9, 0.002 * k, fl * 0.35}, {0, -sign * 0.0075 * k, fl * 0.62}, {1, 0, 0, 0},
                          0.01 * k, kRubber);
    pad->friction[0] = 1.5;
    b.site(finger, sign > 0 ? p + "tip_a" : p + "tip_b", {0, 0, fl});
  }
  arm.tip_a = p + "tip_a", arm.tip_b = p + "tip_b";

  // 카메라: 그리퍼 하우징 +x 쪽 위에 브래킷, 렌즈는 도구 축 (z) 방향에서 바깥 (+x) 으로 tilt 만큼 든다.
  //   tilt = 손가락 끝 · 손바닥 모서리가 세로 화각의 반 + 여유 3° 바깥 (아래) 에 오도록 하는 가장 작은 각
  const double cam_x = gr + 0.018 * k + s.camera_half[2], cam_z = gl * 0.45;
  const double half_fov = s.camera_vertical_fov_deg / 2.0 * kPi / 180.0, margin = 3.0 * kPi / 180.0;
  double tilt = 0.0;
  for (const auto& [px, pz] : {std::pair{finger_half_x, gl + 0.016 * k + fl}, std::pair{gr * 0.55, gl + 0.016 * k}}) {
    const double below = std::atan2(cam_x - px, pz - cam_z);  // 렌즈 축 (도구 z) 에서 그 점이 아래 (−x) 로 벌어진 각
    tilt = std::max(tilt, half_fov + margin - below);
  }
  arm.camera_tilt_deg = tilt * 180.0 / kPi;
  // 사이트 축: x = 보는 쪽 (sin t, 0, cos t), y = (0, −1, 0), z = 화면 위 = 바깥 (cos t, 0, −sin t)
  const double st = std::sin(tilt), ct = std::cos(tilt);
  const mjtNum m[9] = {st, 0, ct, 0, -1, 0, ct, 0, -st};
  mjtNum q[4];
  mju_mat2Quat(q, m);
  const Quat cam_quat{q[0], q[1], q[2], q[3]};
  b.geom(tool, p + "camera_bracket", mjGEOM_BOX, {0.009 * k + s.camera_half[2] / 2.0, 0.012 * k, 0.018 * k}, {gr + 0.009 * k, 0, cam_z},
         {1, 0, 0, 0}, 0.03 * k, kGraphite);
  b.geom(tool, p + "camera_body", mjGEOM_BOX, s.camera_half, {cam_x, 0, cam_z}, cam_quat, 0.07 * k, kCamera);
  const Vec3 lens_at{cam_x + st * s.camera_half[0], 0, cam_z + ct * s.camera_half[0]};
  b.geom(tool, p + "camera_lens", mjGEOM_CYLINDER, {s.camera_half[2] * 0.45, 0.002, 0}, lens_at, {std::cos(tilt / 2.0), 0, std::sin(tilt / 2.0), 0}, -1.0,
         kLens, false);
  arm.camera = p + "camera";
  b.site(tool, arm.camera, lens_at, cam_quat);
  return arm;
}

}  // namespace scenario
