#include "items/item_placement.hpp"

#include <algorithm>
#include <cmath>

#include "srf_engine/math.hpp"

namespace openarm_recycling {

using srf_simulator::render::Pose;
using srf_simulator::render::Vec3;

double ItemPlacement::middle_height(const Item& item) const { return tip == kStanding ? item.height / 2 : tip == kLying ? item.radius : std::hypot(item.height / 2, item.radius); }

double ItemPlacement::across(const Item& item) const {
  using srf_simulator::SolidShape;
  const Pose turn = Pose::yaw(yaw) * Pose::axis_angle({0, 1, 0}, tip) * Pose::yaw(roll);
  double low = 1e9, high = -1e9;
  for (const auto& [name, part] : item.config.parts) {
    if (!part.collides) continue;
    const double c = std::cos(part.yaw), s = std::sin(part.yaw);
    const auto add = [&](double x, double y, double z) {
      const double at = turn.rotate({c * x - s * y + part.x, s * x + c * y + part.y, z + part.z0}).y;
      low = std::min(low, at), high = std::max(high, at);
    };
    if (part.shape == SolidShape::Mesh) for (const auto& p : part.mesh->positions) add(p[0], p[1], p[2]);
    else for (const double x : {-part.a, part.a}) for (const double y : {-1.0, 1.0}) for (const double z : {0.0, part.height}) add(x, y * (part.shape == SolidShape::Box ? part.b : part.a), z);
  }
  return std::max(high - low, 0.0);
}

bool ItemPlacement::fit(const Item& item, double half, double& y) {
  double wide = across(item);
  const bool turns = wide >= 2 * half, flat = item.height < item.radius;
  if (!turns && !flat) return true;  // 다른 것은 난간에서 저절로 굴러 내려온다
  if (turns) {
    const double from = yaw;
    for (int k = 1; k < 36; ++k) {
      auto turned = *this;
      turned.yaw = from + k * srf_engine::math::kPi / 36;
      if (const double least = turned.across(item); least < wide) wide = least, yaw = turned.yaw;
    }
  }
  const double room = half - wide / 2;
  if (room <= 0.0) return false;
  y = std::clamp(y, -room, room);
  return true;
}

srf_simulator::ObjectPose ItemPlacement::pose(const Item& item, const Vec3& middle) const {
  const Pose turn = Pose::yaw(yaw) * Pose::axis_angle({0, 1, 0}, tip) * Pose::yaw(roll);
  const Vec3 down = turn.rotate({0, 0, -item.height / 2});
  return {middle.x + down.x, middle.y + down.y, middle.z + down.z, std::atan2(turn.r[2][1], turn.r[2][2]), std::asin(std::clamp(-turn.r[2][0], -1.0, 1.0)), std::atan2(turn.r[1][0], turn.r[0][0])};
}

}  // namespace openarm_recycling
