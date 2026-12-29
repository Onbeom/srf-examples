#include "scene/belt_scene.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "srf_simulator/render/scene_source.hpp"

namespace openarm_recycling::data_make {

using srf_simulator::render::Pose;
using srf_simulator::render::Vec3;

BeltScene::BeltScene(const srf_simulator::World& world, const std::map<std::string, Item>& items, double speed) : speed_(speed) {
  srf_simulator::render::add_basic_world_instances(world, instances_);
  const auto& objects = world.objects();
  int belt = -2;
  for (std::size_t i = 0; i < objects.size(); ++i) {
    const auto& object = *objects[i];
    const int id = static_cast<int>(i) + 1;  // add_basic_world_instances 가 붙인 번호
    if (object.name.ends_with("belt")) belt = id;
    const auto found = items.find(object.name);
    if (found == items.end()) continue;
    const Item& item = found->second;
    const auto& q = object.orientation;
    const double n = std::sqrt(q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    const Pose turn = n < 1e-9 ? Pose{} : Pose::axis_angle({q[1] / n, q[2] / n, q[3] / n}, 2.0 * std::atan2(n, q[0]));
    const Vec3 axis = turn.rotate({0, 0, 1}), middle = turn.rotate({0, 0, item.height / 2});
    things_.push_back({id, item.kind, item.variant, item.crushed, {object.pose.x + middle.x, object.pose.y + middle.y, object.z + middle.z}, axis, item.height, item.radius});
  }
  if (belt < 0) throw std::runtime_error("the world has no object named belt");
  for (const auto& instance : instances_) flows_.push_back(instance.id == belt || std::any_of(things_.begin(), things_.end(), [&](const Thing& t) { return t.id == instance.id; }));
}

std::vector<srf_simulator::render::Instance> BeltScene::shifted(double x) const {
  auto out = instances_;
  for (std::size_t i = 0; i < out.size(); ++i) if (flows_[i]) out[i].pose.t.x += x;
  return out;
}

}  // namespace openarm_recycling::data_make
