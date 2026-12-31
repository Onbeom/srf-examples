#include "items/item_counter.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <stdexcept>
#include <utility>

namespace openarm_recycling {

namespace {
constexpr double kFloor = 0.25;  // m: 통 밖에서 이보다 낮으면 바닥에 떨어진 것이다 (벨트는 0.86)
}

ItemCounter::ItemCounter(std::vector<LineBin> bins) : bins_(std::move(bins)) {}

void ItemCounter::update(const srf_simulator::World& world, std::vector<LineItem>& items) const {
  for (auto& one : items) {
    if (!one.ended.empty()) continue;
    const auto* body = world.find(one.name);
    if (body == nullptr) continue;
    for (const auto& one_bin : bins_) {
      if (body->z > one_bin.top) continue;
      const auto* bin = world.find(one_bin.name);
      if (bin == nullptr) throw std::runtime_error("the world has no bin named " + one_bin.name);
      const double dx = body->pose.x - bin->pose.x, dy = body->pose.y - bin->pose.y, c = std::cos(bin->pose.theta), s = std::sin(bin->pose.theta);
      if (std::abs(c * dx + s * dy) < one_bin.inside[0] / 2 && std::abs(c * dy - s * dx) < one_bin.inside[1] / 2) one.ended = one_bin.name;
    }
    if (one.ended.empty() && body->z < kFloor) one.ended = "floor";
  }
}

std::string ItemCounter::report(const std::vector<LineItem>& items) const {
  struct Score {
    int right = 0, wrong = 0, missed = 0, pierced = 0;  // 제 통 · 남의 통 · 팔이 맡은 종류인데 벨트 끝이나 바닥으로
    std::map<std::string, int> places;
  };
  std::map<std::string, Score> table;
  for (const auto& one : items) {
    const auto bin = std::find_if(bins_.begin(), bins_.end(), [&](const LineBin& bin) { return bin.name == one.ended; });
    std::vector<std::string> rows{one.item.kind};  // 종류마다, 그 안의 물건마다
    if (!one.item.variant.empty()) rows.push_back(one.item.kind + " " + one.item.variant);
    for (const auto& row : rows) {
      auto& score = table[row];
      ++score.places[one.ended.empty() ? "line" : one.ended];
      if (one.ended.empty()) continue;
      if (bin != bins_.end() && bin->takes(one.item.kind)) ++(one.pierced ? score.pierced : score.right);
      else if (bin != bins_.end() && !bin->arm.empty()) ++score.wrong;
      else ++score.missed;
    }
  }
  std::string out;
  for (const auto& [kind, score] : table) {
    out += kind + ": right " + std::to_string(score.right) + ", wrong " + std::to_string(score.wrong) + ", missed " + std::to_string(score.missed) + (score.pierced > 0 ? ", pierced " + std::to_string(score.pierced) : "") + " |";
    for (const auto& [place, count] : score.places) out += " " + place + " " + std::to_string(count);
    out += "\n";
  }
  return out;
}

}  // namespace openarm_recycling
