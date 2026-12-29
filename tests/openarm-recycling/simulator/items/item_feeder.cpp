#include "items/item_feeder.hpp"

#include <cmath>
#include <utility>

#include "srf_engine/util/yaml.hpp"

namespace openarm_recycling {

namespace {
data_make::ItemShop shop(const std::string& items, const srf_simulator::Paths& paths, const std::string& prints) {
  const auto file = srf_engine::yaml::resolve_path(items, {}, paths);
  return data_make::ItemShop(srf_engine::yaml::load(file)["items"], file, paths, prints);
}
}  // namespace

ItemFeeder::ItemFeeder(const srf_engine::Json& line, const srf_simulator::Paths& paths, std::uint32_t seed) : feed_(line["feed"]), shop_(shop(line["items"].as_string(), paths, prints_.path().toStdString())), dice_(seed), keep_(static_cast<std::size_t>(line["feed"]["keep"].as_int())) {}

void ItemFeeder::update(srf_simulator::World& world) {
  if (world.time() < next_) return;
  clear(world);
  next_ = world.time() + dice_.range(feed_["every"]);
  LineItem one{"item_" + std::to_string(items_.size()), shop_.make(dice_), {}};
  const double y = dice_.range(feed_["y"]), yaw = dice_.angle(), above = feed_["top"].as_double() + 0.02;
  auto& pose = one.item.config.pose;
  pose = {feed_["x"].as_double(), y, above, 0.0, 0.0, yaw};
  if (dice_.chance(feed_["lying"])) {  // x 둘레로 눕히면 긴 축이 (sin yaw, −cos yaw) 를 본다. pose 는 밑면의 가운데
    pose.roll = 1.5707963, pose.z = above + one.item.radius;
    pose.x -= std::sin(yaw) * one.item.height / 2, pose.y += std::cos(yaw) * one.item.height / 2;
  }
  one.item.config.name = one.name;
  world.add(one.item.config);
  items_.push_back(std::move(one));
}

void ItemFeeder::clear(srf_simulator::World& world) {
  std::size_t kept = 0;
  for (auto one = items_.rbegin(); one != items_.rend(); ++one) {
    if (one->ended.empty() || ++kept <= keep_) continue;
    if (auto* body = world.find(one->name)) world.remove(body);
  }
}

}  // namespace openarm_recycling
