#include "world/line_world.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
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

void LineWorld::move_back_robots(double by) {
  const auto back = [by](auto& pose) { pose.y += pose.y < 0.0 ? -by : by; };
  for (auto& object : config_.objects) if (object.name.starts_with("stand_") || object.name.find("_bin_") != std::string::npos) back(object.pose);
  for (auto& robot : config_.robots) back(robot.object.pose);
}

void LineWorld::turn_robot(const std::string& name, double by) {
  const auto robot = std::find_if(config_.robots.begin(), config_.robots.end(), [&](const auto& one) { return one.object.name == name; });
  if (robot == config_.robots.end()) throw std::runtime_error("turn: the world has no robot named " + name);
  auto& facing = robot->object.pose.yaw;
  facing += std::sin(facing) > 0.0 ? by : -by;  // 벨트를 사이에 두고 마주 선다: 도는 쪽이 서로 반대다
}

void LineWorld::widen_belt(double by) {
  const std::function<void(srf_simulator::ObjectConfig&)> widen = [&](srf_simulator::ObjectConfig& object) {
    for (auto& [name, part] : object.parts) {
      part.y *= by, part.b *= by;
      if (part.mesh) part.mesh = srf_simulator::warped(*part.mesh, [by](srf_simulator::Vec3f p) { return srf_simulator::Vec3f{p[0], p[1] * by, p[2]}; });
    }
    for (auto& inner : object.objects) widen(inner);
  };
  for (auto& object : config_.objects) if (std::any_of(object.objects.begin(), object.objects.end(), [](const auto& inner) { return inner.belt.has_value(); })) widen(object);
}

void LineWorld::raise_robots(double by) {
  for (auto& object : config_.objects) if (object.name.starts_with("stand_")) for (auto& [name, part] : object.parts) part.height += by;
  for (auto& robot : config_.robots) robot.object.pose.z += by;
}

}  // namespace openarm_recycling
