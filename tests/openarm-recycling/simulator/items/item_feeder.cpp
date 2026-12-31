#include "items/item_feeder.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "items/item_placement.hpp"
#include "items/neck_fit.hpp"
#include "srf_engine/util/yaml.hpp"

namespace openarm_recycling {

namespace {
// 나오는 몫은 벨트 줄의 것 (feed.shares): 물건 설정의 share 는 검출기가 배우는 몫이다. 안 적힌 종류는 안 나온다
ItemShop shop(const srf_engine::Json& line, const srf_simulator::Paths& paths, const std::string& prints) {
  const auto file = srf_engine::yaml::resolve_path(line["items"].as_string(), {}, paths);
  auto items = srf_engine::yaml::load(file);
  const auto& shares = line["feed"]["shares"];
  const std::string where = file + ": no kind named ";
  for (const auto& [kind, share] : shares.as_object()) if (!items["kinds"].contains(kind)) throw std::runtime_error(where + kind);
  std::vector<std::string> kinds;
  for (const auto& [kind, values] : items["kinds"].as_object()) kinds.push_back(kind);
  for (const auto& kind : kinds) items["kinds"][kind]["share"] = shares.contains(kind) ? shares[kind] : srf_engine::Json(0.0);
  return ItemShop(items, file, paths, prints);
}
}  // namespace

ItemFeeder::ItemFeeder(const srf_engine::Json& line, const srf_simulator::Paths& paths, std::uint32_t seed) : feed_(line["feed"]), top_(line["belt"]["top"].as_double()), half_(line["belt"]["half"].as_double()), shop_(shop(line, paths, prints_.path().toStdString())), seed_(seed), dice_(seed), keep_(static_cast<std::size_t>(line["feed"]["keep"].as_int())) {}

void ItemFeeder::update(srf_simulator::World& world) {
  if (world.time() < next_) return;
  clear(world);
  next_ = world.time() + dice_.range(feed_["every"]);
  Dice own(seed_ + 7919U * static_cast<std::uint32_t>(items_.size() + too_wide_.size() + 1));  // 물건마다 제 주사위: 한 물건의 모양을 바꿔도 뒤의 물건은 그대로다
  LineItem one{"item_" + std::to_string(items_.size()), shop_.make(own), {}};
  const auto& necks = feed_["necks"].as_array();
  if (std::any_of(necks.begin(), necks.end(), [&](const auto& kind) { return kind.as_string() == one.item.kind; })) NeckFit::add(one.item);
  double y = dice_.range(feed_["y"]);
  ItemPlacement placement;
  placement.yaw = dice_.angle();
  if (dice_.chance(feed_["lying"])) placement.tip = ItemPlacement::lying(one.item);
  if (!placement.fit(one.item, half_, y)) return static_cast<void>(too_wide_.push_back(one.item.kind + "/" + one.item.variant));
  one.item.config.pose = placement.pose(one.item, {feed_["x"].as_double(), y, top_ + 0.02 + placement.middle_height(one.item)});
  one.item.config.name = one.name;
  one.item.config.physics.grip_stiffness = feed_["grip_stiffness"].as_double();
  world.add(one.item.config);
  items_.push_back(std::move(one));
}

std::string ItemFeeder::report() const {
  if (too_wide_.empty()) return {};
  std::string out = "feed: " + std::to_string(too_wide_.size()) + " items not fed, wider than the belt between its rails:";
  for (const auto& name : too_wide_) out += " " + name;
  return out + "\n";
}

void ItemFeeder::clear(srf_simulator::World& world) {
  std::size_t kept = 0;
  for (auto one = items_.rbegin(); one != items_.rend(); ++one) {
    if (one->ended.empty() || ++kept <= keep_) continue;
    if (auto* body = world.find(one->name)) world.remove(body);
  }
}

}  // namespace openarm_recycling
