#include "items/item_placement.hpp"

#include <algorithm>
#include <cmath>

namespace openarm_recycling {

using srf_simulator::render::Pose;
using srf_simulator::render::Vec3;

double ItemPlacement::middle_height(const Item& item) const { return tip == kStanding ? item.height / 2 : tip == kLying ? item.radius : std::hypot(item.height / 2, item.radius); }

srf_simulator::ObjectPose ItemPlacement::pose(const Item& item, const Vec3& middle) const {
  const Pose turn = Pose::yaw(yaw) * Pose::axis_angle({0, 1, 0}, tip) * Pose::yaw(roll);
  const Vec3 down = turn.rotate({0, 0, -item.height / 2});
  return {middle.x + down.x, middle.y + down.y, middle.z + down.z, std::atan2(turn.r[2][1], turn.r[2][2]), std::asin(std::clamp(-turn.r[2][0], -1.0, 1.0)), std::atan2(turn.r[1][0], turn.r[0][0])};
}

}  // namespace openarm_recycling
