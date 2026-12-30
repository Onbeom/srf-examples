#include "items/item_placement.hpp"

#include <algorithm>
#include <cmath>

namespace openarm_recycling {

using srf_simulator::render::Pose;
using srf_simulator::render::Vec3;

double ItemPlacement::middle_height(const Item& item) const { return tip == kStanding ? item.height / 2 : tip == kLying ? item.radius : std::hypot(item.height / 2, item.radius); }

double ItemPlacement::between_rails(const Item& item, double y, double half) {
  constexpr double kRoom = 0.015, kTurn = 0.2618;  // m: 부딪히는 조각은 보이는 것보다 크다 · 15°
  const double first = yaw;
  double least = 1e9, best = yaw, middle = 0.0;
  for (int k = 0; k < 12; ++k) {
    yaw = first + (k % 2 == 0 ? -kTurn : kTurn) * ((k + 1) / 2);
    const Pose turn = Pose::yaw(yaw) * Pose::axis_angle({0, 1, 0}, tip) * Pose::yaw(roll);
    double low = 1.0, high = -1.0;
    for (const auto& [name, part] : item.config.parts) {
      if (!part.visible || part.mesh == nullptr) continue;
      for (const auto& p : part.mesh->positions) {
        const double at = turn.rotate({p[0] + part.x, p[1] + part.y, p[2] + part.z0 - item.height / 2}).y;
        low = std::min(low, at), high = std::max(high, at);
      }
    }
    if (high - low <= 2 * (half - kRoom)) return std::clamp(y, kRoom - half - low, half - kRoom - high);
    if (high - low < least) least = high - low, best = yaw, middle = (low + high) / 2;
  }
  yaw = best;
  return -middle;  // 벨트보다 넓다: 한가운데에
}

srf_simulator::ObjectPose ItemPlacement::pose(const Item& item, const Vec3& middle) const {
  const Pose turn = Pose::yaw(yaw) * Pose::axis_angle({0, 1, 0}, tip) * Pose::yaw(roll);
  const Vec3 down = turn.rotate({0, 0, -item.height / 2});
  return {middle.x + down.x, middle.y + down.y, middle.z + down.z, std::atan2(turn.r[2][1], turn.r[2][2]), std::asin(std::clamp(-turn.r[2][0], -1.0, 1.0)), std::atan2(turn.r[1][0], turn.r[0][0])};
}

}  // namespace openarm_recycling
