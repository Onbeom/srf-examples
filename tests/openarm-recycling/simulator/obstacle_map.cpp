#include "obstacle_map.hpp"

#include <cmath>

#include "srf_simulator/physics.hpp"

namespace openarm_recycling {

srf_manipulation::PlanningScene::Map obstacle_map(const srf_simulator::World& world, const srf_engine::msgs::Pose2D& around) {
  using srf_manipulation::PlanningScene;
  PlanningScene::Map map;
  const double v = map.voxel_size;
  map.low = {static_cast<int>(std::floor((around.x - 1.0) / v)), static_cast<int>(std::floor((around.y - 1.0) / v)), static_cast<int>(std::floor(0.4 / v))};
  map.size = {static_cast<int>(2.0 / v), static_cast<int>(2.0 / v), static_cast<int>(1.2 / v)};
  map.cells.assign(static_cast<std::size_t>(map.size[0]) * map.size[1] * map.size[2], PlanningScene::Cell::kFree);
  const auto* model = world.physics()->model();
  const auto* data = world.physics()->data();
  for (int g = 0; g < model->ngeom; ++g) {
    if (model->geom_type[g] != mjGEOM_BOX || model->body_weldid[model->geom_bodyid[g]] != 0 || (model->geom_contype[g] | model->geom_conaffinity[g]) == 0) continue;
    const mjtNum *size = model->geom_size + 3 * g, *at = data->geom_xpos + 3 * g, *turn = data->geom_xmat + 9 * g;
    int from[3], to[3];
    for (int a = 0; a < 3; ++a) {
      const double reach = std::abs(turn[3 * a]) * size[0] + std::abs(turn[3 * a + 1]) * size[1] + std::abs(turn[3 * a + 2]) * size[2];
      from[a] = std::max(0, static_cast<int>(std::floor((at[a] - reach) / v)) - map.low[a]);
      to[a] = std::min(map.size[a] - 1, static_cast<int>(std::floor((at[a] + reach) / v)) - map.low[a]);
    }
    for (int z = from[2]; z <= to[2]; ++z) for (int y = from[1]; y <= to[1]; ++y) for (int x = from[0]; x <= to[0]; ++x) {
      const double d[3] = {(x + map.low[0] + 0.5) * v - at[0], (y + map.low[1] + 0.5) * v - at[1], (z + map.low[2] + 0.5) * v - at[2]};
      bool inside = true;
      for (int a = 0; a < 3; ++a) inside = inside && std::abs(turn[a] * d[0] + turn[3 + a] * d[1] + turn[6 + a] * d[2]) <= size[a];
      if (inside) map.cells[(static_cast<std::size_t>(z) * map.size[1] + y) * map.size[0] + x] = PlanningScene::Cell::kOccupied;
    }
  }
  return map;
}

}  // namespace openarm_recycling
