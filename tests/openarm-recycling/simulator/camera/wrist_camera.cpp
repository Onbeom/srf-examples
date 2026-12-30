#include "camera/wrist_camera.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include "srf_engine/math.hpp"

namespace openarm_recycling {

namespace {
srf_engine::msgs::Transform transform(const srf_simulator::render::Pose& pose) {
  const auto& r = pose.r;
  // 넷 중 가장 큰 것에서 나눈다: 똑바로 아래를 보는 손은 w 가 0 이다
  const std::array<double, 4> square{1 + r[0][0] - r[1][1] - r[2][2], 1 - r[0][0] + r[1][1] - r[2][2], 1 - r[0][0] - r[1][1] + r[2][2], 1 + r[0][0] + r[1][1] + r[2][2]};  // 4x² · 4y² · 4z² · 4w²
  const double xy = r[0][1] + r[1][0], xz = r[0][2] + r[2][0], yz = r[1][2] + r[2][1], wx = r[2][1] - r[1][2], wy = r[0][2] - r[2][0], wz = r[1][0] - r[0][1];
  srf_engine::msgs::Quaternion q;
  switch (std::max_element(square.begin(), square.end()) - square.begin()) {
    case 0: q = {square[0], xy, xz, wx}; break;
    case 1: q = {xy, square[1], yz, wy}; break;
    case 2: q = {xz, yz, square[2], wz}; break;
    default: q = {wx, wy, wz, square[3]};
  }
  return {{pose.t.x, pose.t.y, pose.t.z}, srf_engine::math::normalize(q)};
}
}  // namespace

std::optional<DepthPicture> WristCamera::look() {
  const auto scene = eye_.look();
  if (!scene) return std::nullopt;
  auto frame = SceneEye::draw(*scene, {});
  if (noisy_) noise_.add(frame);
  const auto& lens = scene->camera;
  return DepthPicture{frame.width, frame.height, lens.fx, lens.fy, lens.cx, lens.cy, std::move(frame.depth_mm), transform(lens.world_from_optical), transform(scene->links.at(tip_)), scene->time};
}

}  // namespace openarm_recycling
