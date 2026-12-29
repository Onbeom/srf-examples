#include "scene/belt_scene.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <stdexcept>

#include "srf_simulator/render/scene_source.hpp"

namespace openarm_recycling::data_make {

using srf_engine::Json;
using srf_simulator::ObjectConfig;
using srf_simulator::WorldConfig;
using srf_simulator::render::Pose;
using srf_simulator::render::Vec3;

namespace {

// line/belt/mesh_1 → 물건 line 안의 물건 belt 의 부품 mesh_1. 부품 이름이 없는 물건은 floor/
srf_simulator::SolidPart& part_at(std::vector<ObjectConfig>& objects, const std::string& path) {
  const auto slash = path.find('/');
  const std::string name = path.substr(0, slash), rest = path.substr(slash + 1);
  const auto object = std::find_if(objects.begin(), objects.end(), [&](const ObjectConfig& one) { return one.name == name; });
  if (slash == std::string::npos || object == objects.end()) throw std::runtime_error("surfaces: no object for " + path);
  if (rest.find('/') != std::string::npos) return part_at(object->objects, rest);
  const auto part = std::find_if(object->parts.begin(), object->parts.end(), [&](const auto& one) { return one.first == rest; });
  if (part == object->parts.end()) throw std::runtime_error("surfaces: no part for " + path);
  return part->second;
}

}  // namespace

BeltScene::BeltScene(const Json& config, const WorldConfig& base, const ItemShop& shop, const srf_simulator::Paths& paths, double center, double raise, Dice& dice) {
  WorldConfig world = base;
  for (auto& object : world.objects) if (object.name.starts_with("stand_")) for (auto& [name, part] : object.parts) part.height += raise;
  repaint(world, config["surfaces"], paths.packages.at("srf_simulator") + "/textures/", dice);
  furnish(world, config["backdrop"], paths, dice);
  const auto items = drop(world, config["drop"], shop, center, dice);
  speed_ = dice.chance(config["belt"]["still"]) ? 0.0 : dice.range(config["belt"]["speed"]);

  world_ = std::make_unique<srf_simulator::World>(world);
  for (int i = 0; i < static_cast<int>(config["drop"]["settle"].as_double() / 0.01); ++i) world_->step(0.01);

  srf_simulator::render::add_basic_world_instances(*world_, instances_);
  const auto& objects = world_->objects();
  int belt = -2;
  for (std::size_t i = 0; i < objects.size(); ++i) {
    const auto& object = *objects[i];
    const int id = static_cast<int>(i) + 1;  // add_basic_world_instances 가 붙인 번호
    if (object.name.ends_with("belt")) belt = id;
    if (!object.name.starts_with("item_")) continue;
    const Item& item = items.at(std::stoul(object.name.substr(5)));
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

void BeltScene::repaint(WorldConfig& world, const Json& surfaces, const std::string& textures, Dice& dice) const {
  for (const auto& one : surfaces.as_array()) {
    const bool change = dice.chance(one["chance"]);
    const std::string texture = textures + dice.pick(one["textures"]);
    const double size = dice.range(one["size"]), shade = dice.range(one["shade"]), tint = one["tint"].as_double();
    const auto color = dice.color(1.0 - tint, 1.0);
    if (!change) continue;
    auto& part = part_at(world.objects, one["part"].as_string());
    part.surface.texture = texture, part.surface.size = size;
    for (std::size_t k = 0; k < 3; ++k) part.color[k] = shade * color[k];
  }
}

void BeltScene::furnish(WorldConfig& world, const Json& backdrop, const srf_simulator::Paths& paths, Dice& dice) const {
  const int count = dice.count(backdrop["count"]);
  for (int i = 0; i < count; ++i) {
    ObjectConfig object = ObjectConfig::load(srf_engine::yaml::resolve_path(dice.pick(backdrop["files"]), "", paths), paths);
    object.name = "backdrop_" + std::to_string(i);
    object.body_type = srf_simulator::BodyType::Static;
    object.pose = {dice.range(backdrop["x"]), dice.range(backdrop["y"]), 0.0, 0.0, 0.0, dice.angle()};
    world.objects.push_back(std::move(object));
  }
}

// 벨트 위 공중에 겹치지 않게 띄운다: 겹친 채 시작하면 물리가 튕겨 낸다
std::vector<Item> BeltScene::drop(WorldConfig& world, const Json& config, const ItemShop& shop, double center, Dice& dice) {
  std::vector<Item> items;
  std::vector<std::pair<Vec3, double>> balls;
  const int count = dice.chance(config["empty"]) ? 0 : dice.count(config["count"]);
  const bool heap = dice.chance(config["heap"]);  // 한곳에 몰린 장면
  const double heap_x = center + dice.range(config["x"]), top = config["top"].as_double();
  for (int i = 0; i < count; ++i) {
    Item item = shop.make(dice);
    double x = center + dice.range(config["x"]);
    if (heap) x = heap_x + (x - heap_x) * 0.25;
    const double y = dice.range(config["y"]), ball = std::hypot(item.height / 2, item.radius), drawn = dice.range(0.0, 1.0), lying = config["lying"].as_double(), tilted = config["tilted"].as_double();
    const double tip = drawn < lying ? 1.5708 : drawn < lying + tilted ? dice.range(0.0, 3.1416) : 0.0;
    const double roll = dice.angle(), yaw = dice.angle();
    double z = top + 0.01 + (tip == 0.0 ? item.height / 2 : tip == 1.5708 ? item.radius : ball);
    const auto hit = [&](const auto& other) { return std::hypot(other.first.x - x, other.first.y - y, other.first.z - z) < other.second + ball; };
    while (std::any_of(balls.begin(), balls.end(), hit)) z += 0.03;
    balls.push_back({{x, y, z}, ball});
    // 물건의 축 둘레로 roll 만큼 돌린 다음 tip 만큼 눕히고 yaw 로 돌린다
    const Pose turn = Pose::yaw(yaw) * Pose::axis_angle({0, 1, 0}, tip) * Pose::yaw(roll);
    const Vec3 down = turn.rotate({0, 0, -item.height / 2});
    item.config.name = "item_" + std::to_string(i);
    item.config.pose = {x + down.x, y + down.y, z + down.z, std::atan2(turn.r[2][1], turn.r[2][2]), std::asin(std::clamp(-turn.r[2][0], -1.0, 1.0)), std::atan2(turn.r[1][0], turn.r[0][0])};
    world.objects.push_back(item.config);
    items.push_back(std::move(item));
  }
  return items;
}

}  // namespace openarm_recycling::data_make
