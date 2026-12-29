#include "items/item_counter.hpp"

#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace openarm_recycling {

namespace {
constexpr double kFloor = 0.25;  // m: 통 밖에서 이보다 낮으면 바닥에 떨어진 것이다 (벨트는 0.86)
}

ItemCounter::ItemCounter(const srf_engine::Json& line) {
  for (const auto& [name, kind] : line["bins"].as_object()) bins_[name] = kind.as_string();
  for (std::size_t i = 0; i < 3; ++i) inside_[i] = line["bin_inside"].as_array().at(i).as_double();
}

void ItemCounter::update(const srf_simulator::World& world, std::vector<LineItem>& items) const {
  for (auto& one : items) {
    if (!one.ended.empty()) continue;
    const auto* body = world.find(one.name);
    if (body == nullptr) continue;
    if (body->z > inside_[2]) continue;
    for (const auto& [name, kind] : bins_) {
      const auto* bin = world.find(name);
      if (bin == nullptr) throw std::runtime_error("the world has no bin named " + name);
      const double dx = body->pose.x - bin->pose.x, dy = body->pose.y - bin->pose.y, c = std::cos(bin->pose.theta), s = std::sin(bin->pose.theta);
      if (std::abs(c * dx + s * dy) < inside_[0] / 2 && std::abs(c * dy - s * dx) < inside_[1] / 2) one.ended = name;
    }
    if (one.ended.empty() && body->z < kFloor) one.ended = "floor";
  }
}

std::string ItemCounter::report(const std::vector<LineItem>& items) const {
  std::map<std::string, std::map<std::string, int>> table;  // 종류 → 자리 → 수
  for (const auto& one : items) ++table[one.item.kind][one.ended.empty() ? "line" : one.ended];
  std::string out;
  for (const auto& [kind, places] : table) {
    out += kind + ":";
    for (const auto& [place, count] : places) out += " " + place + " " + std::to_string(count);
    out += "\n";
  }
  return out;
}

}  // namespace openarm_recycling
