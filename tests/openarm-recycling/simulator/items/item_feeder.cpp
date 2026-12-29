#include "items/item_feeder.hpp"

#include <cmath>
#include <utility>

namespace openarm_recycling {

ItemFeeder::ItemFeeder(const srf_engine::Json& line, const srf_simulator::Paths& paths, std::uint32_t seed) : feed_(line["feed"]), shop_(line["items"], {}, paths), dice_(seed) {}

void ItemFeeder::update(srf_simulator::World& world) {
  if (world.time() < next_) return;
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

}  // namespace openarm_recycling
