#include "world/line_world.hpp"

#include <algorithm>
#include <stdexcept>

namespace openarm_recycling {

LineWorld::LineWorld(const std::string& file, const std::string& layout, const srf_simulator::Paths& paths) : config_(srf_simulator::WorldConfig::load(file, paths)) {
  if (!layout.empty()) {
    const auto found = std::find_if(config_.one_of.begin(), config_.one_of.end(), [&](const auto& one) { return one.name == layout; });
    if (found == config_.one_of.end()) throw std::runtime_error(file + " has no layout named " + layout);
    config_ = srf_simulator::WorldConfig(*found);
  }
  (void)belt_speed();  // 벨트가 없으면 여기서 던진다
}

double LineWorld::belt_speed() const {
  for (const auto& object : config_.objects) for (const auto& part : object.objects) if (part.belt) return part.belt->speed;
  throw std::runtime_error("the world has no belt");
}

void LineWorld::stop_belt() {
  for (auto& object : config_.objects) for (auto& part : object.objects) if (part.belt) part.belt->speed = 0.0;
}

void LineWorld::raise_robots(double by) {
  for (auto& object : config_.objects) if (object.name.starts_with("stand_")) for (auto& [name, part] : object.parts) part.height += by;
  for (auto& robot : config_.robots) robot.object.pose.z += by;
}

}  // namespace openarm_recycling
