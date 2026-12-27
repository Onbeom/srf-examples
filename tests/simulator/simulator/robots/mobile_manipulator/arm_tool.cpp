#include "robots/mobile_manipulator/arm_tool.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace scenario {

namespace {

constexpr double kPi = 3.14159265358979323846;
const Look kGraphite{{0.17, 0.17, 0.19}, "plastic", 0.15, 0.3};
const Look kRubber{{0.9, 0.9, 0.9}, "rubber", 0.05, 0.05};
const Look kCamera{{0.7, 0.7, 0.72}, "plastic_2", 0.08, 0.6};
const Look kLens{{0.3, 0.3, 0.35}, "plastic_2", 0.05, 0.9};

// 막대 관성 (질량 m, 길이 L, 반지름 r, 축 z)
Vec3 rod(double m, double length, double r) {
  const double side = m * (3.0 * r * r + length * length) / 12.0;
  return {side, side, m * r * r / 2.0};
}

}  // namespace

ArmToolSpec ArmToolSpec::robotiq_2f85_d435() {
  ArmToolSpec s{};
  s.gripper_radius = 0.042, s.gripper_length = 0.075, s.finger_length = 0.06, s.finger_stroke = 0.0425;
  s.camera_half = {0.0125, 0.045, 0.0125}, s.camera_vertical_fov_deg = 58.0;  // D435 깊이 세로 화각
  return s;
}

ArmToolSpec ArmToolSpec::small_d405() {
  ArmToolSpec s{};
  s.gripper_radius = 0.03, s.gripper_length = 0.055, s.finger_length = 0.045, s.finger_stroke = 0.025;
  s.camera_half = {0.0115, 0.021, 0.021}, s.camera_vertical_fov_deg = 58.0;  // D405 세로 화각
  return s;
}

ArmTool build_arm_tool(RobotBuilder& b, mjsBody* tool, const std::string& p, const ArmToolSpec& s, double k) {
  ArmTool tool_out;
  b.inertial(tool, 0.9 * k * k * k, {0, 0, s.gripper_length / 2.0}, rod(0.9 * k * k * k, s.gripper_length, s.gripper_radius));  // 그리퍼 · 카메라 (2F-85 0.9 kg 급)

  // 그리퍼: 하우징 (원기둥) + 손바닥 판 + 손가락 둘 (y 로 미끄러짐, 안쪽 고무 패드)
  const double gr = s.gripper_radius, gl = s.gripper_length, fl = s.finger_length;
  b.geom(tool, p + "gripper_body", mjGEOM_CYLINDER, {gr, gl / 2.0, 0}, {0, 0, gl / 2.0}, {1, 0, 0, 0}, 0.6 * k, kGraphite);
  b.geom(tool, p + "gripper_palm", mjGEOM_BOX, {gr * 0.55, gr * 1.15, 0.008 * k}, {0, 0, gl + 0.008 * k}, {1, 0, 0, 0}, 0.1 * k, kGraphite);
  const Motor finger_motor{400.0 * k, 20.0 * k, 40.0 * k};
  tool_out.gripper = p + "gripper";
  const double finger_half_x = 0.011 * k;
  for (const double sign : {1.0, -1.0}) {
    const std::string name = tool_out.gripper + (sign > 0 ? "_a" : "_b");
    mjsBody* finger = b.body(tool, name + "_link", {0, sign * 0.008 * k, gl + 0.016 * k});
    b.slide(finger, name, {0, sign, 0}, 0.0, s.finger_stroke, finger_motor);
    b.geom(finger, name + "_geom", mjGEOM_BOX, {finger_half_x, 0.006 * k, fl / 2.0}, {0, 0, fl / 2.0}, {1, 0, 0, 0}, 0.08 * k, kGraphite);
    mjsGeom* pad = b.geom(finger, name + "_pad", mjGEOM_BOX, {finger_half_x * 0.9, 0.002 * k, fl * 0.35}, {0, -sign * 0.0075 * k, fl * 0.62}, {1, 0, 0, 0},
                          0.01 * k, kRubber);
    pad->friction[0] = 1.5;
    b.site(finger, sign > 0 ? p + "tip_a" : p + "tip_b", {0, 0, fl});
  }
  tool_out.tip_a = p + "tip_a", tool_out.tip_b = p + "tip_b";

  // 카메라: 그리퍼 하우징 +x 쪽 위에 브래킷, 렌즈는 도구 축 (z) 방향에서 바깥 (+x) 으로 tilt 만큼 든다.
  //   tilt = 손가락 끝 · 손바닥 모서리가 세로 화각의 반 + 여유 3° 바깥 (아래) 에 오도록 하는 가장 작은 각
  const double cam_x = gr + 0.018 * k + s.camera_half[2], cam_z = gl * 0.45;
  const double half_fov = s.camera_vertical_fov_deg / 2.0 * kPi / 180.0, margin = 3.0 * kPi / 180.0;
  double tilt = 0.0;
  for (const auto& [px, pz] : {std::pair{finger_half_x, gl + 0.016 * k + fl}, std::pair{gr * 0.55, gl + 0.016 * k}}) {
    const double below = std::atan2(cam_x - px, pz - cam_z);  // 렌즈 축 (도구 z) 에서 그 점이 아래 (−x) 로 벌어진 각
    tilt = std::max(tilt, half_fov + margin - below);
  }
  tool_out.camera_tilt_deg = tilt * 180.0 / kPi;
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
  tool_out.camera = p + "camera";
  b.site(tool, tool_out.camera, lens_at, cam_quat);
  return tool_out;
}

}  // namespace scenario
