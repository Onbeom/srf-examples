#include "engine/picking/shared_middle.hpp"

#include <algorithm>
#include <utility>

#include "srf_engine/math.hpp"

namespace openarm_recycling {

SharedMiddle::Map SharedMiddle::walled(Map map, const srf_engine::msgs::Transform& world_from_robot, bool left, double from) {
  const auto robot_from_world = srf_engine::math::inverse(world_from_robot);
  std::size_t cell = 0;
  for (int z = 0; z < map.size[2]; ++z) for (int y = 0; y < map.size[1]; ++y) for (int x = 0; x < map.size[0]; ++x, ++cell) {
    const auto at = srf_engine::math::apply(robot_from_world, srf_engine::msgs::Vector3{(map.low[0] + x + 0.5) * map.voxel_size, (map.low[1] + y + 0.5) * map.voxel_size, 0.0});
    if (at.x > kFront && (left ? at.y : -at.y) < from) map.cells[cell] = srf_manipulation::PlanningScene::Cell::kOccupied;
  }
  return map;
}

bool SharedMiddle::enter(const void* arm, ArmWay way, double now, const Apart& apart) {
  constexpr double kStep = 0.1, kSlack = 0.2;  // s: 이만큼씩 보고, 저마다 적은 때보다 이만큼 이르거나 늦어도 만나지 않아야 한다
  const std::lock_guard lock(mutex_);
  for (const auto& [other, its] : ways_) {
    if (other == arm) continue;
    const double end = std::max(way.end(), its.end()) + kSlack;  // 그 뒤로는 둘 다 서 있다
    for (double t = now; t < end + kStep; t += kStep) {
      const auto theirs = its.inside(t, kSlack);
      if (theirs.empty()) continue;
      for (auto& mine : way.inside(t, 0.0)) for (const auto& there : theirs) {
        auto both = mine;
        both.insert(there.begin(), there.end());
        if (!apart(both)) return false;
      }
    }
  }
  ways_.insert_or_assign(arm, std::move(way));
  return true;
}

void SharedMiddle::stand(const void* arm, ArmWay way) {
  const std::lock_guard lock(mutex_);
  ways_.insert_or_assign(arm, std::move(way));
}

}  // namespace openarm_recycling
