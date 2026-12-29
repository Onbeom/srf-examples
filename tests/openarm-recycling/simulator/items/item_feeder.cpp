#include "items/item_feeder.hpp"

#include <utility>

#include "items/item_placement.hpp"
#include "srf_engine/util/yaml.hpp"

namespace openarm_recycling {

namespace {
ItemShop shop(const std::string& items, const srf_simulator::Paths& paths, const std::string& prints) {
  const auto file = srf_engine::yaml::resolve_path(items, {}, paths);
  return ItemShop(srf_engine::yaml::load(file), file, paths, prints);
}
}  // namespace

ItemFeeder::ItemFeeder(const srf_engine::Json& line, const srf_simulator::Paths& paths, std::uint32_t seed) : feed_(line["feed"]), top_(line["belt"]["top"].as_double()), shop_(shop(line["items"].as_string(), paths, prints_.path().toStdString())), dice_(seed), keep_(static_cast<std::size_t>(line["feed"]["keep"].as_int())) {}

void ItemFeeder::update(srf_simulator::World& world) {
  if (world.time() < next_) return;
  clear(world);
  next_ = world.time() + dice_.range(feed_["every"]);
  LineItem one{"item_" + std::to_string(items_.size()), shop_.make(dice_), {}};
  const double y = dice_.range(feed_["y"]);
  ItemPlacement placement;
  placement.yaw = dice_.angle();
  if (dice_.chance(feed_["lying"])) placement.tip = ItemPlacement::lying(one.item);
  one.item.config.pose = placement.pose(one.item, {feed_["x"].as_double(), y, top_ + 0.02 + placement.middle_height(one.item)});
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
