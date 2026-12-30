#include "engine/picking/shared_middle.hpp"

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

}  // namespace openarm_recycling
