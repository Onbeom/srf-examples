#include "items/belt_watch.hpp"

#include <algorithm>
#include <cstdio>
#include <utility>

#include "srf_simulator/objects/solid/solid.hpp"
#include "srf_simulator/physics.hpp"

namespace openarm_recycling {

void BeltWatch::update(double time, const std::vector<BeltItem>& items, const Pairs& touching) {
  const double dt = time - std::exchange(last_, time);
  for (const auto& item : items) {
    const auto& at = item.center.translation;
    auto& seen = seen_.try_emplace(item.name, Seen{at.x, time}).first->second;
    seen.low = std::min(seen.low, at.z);
    if (at.z > seen.low + 0.04) seen.x = at.x, seen.since = time;  // 손에 들려 있다
    if (time - seen.since < kLong) continue;
    if (at.x - seen.x < slow_ * (time - seen.since)) seen.stood += time - seen.since, seen.at[0] = at.x, seen.at[1] = at.y;
    seen.x = at.x, seen.since = time;
  }
  for (const auto& [a, b] : touching) seen_[a].beside += dt, seen_[b].beside += dt;
}

std::string BeltWatch::report() const {
  int stood = 0, beside = 0;
  const auto longest = std::max_element(seen_.begin(), seen_.end(), [](const auto& a, const auto& b) { return a.second.stood < b.second.stood; });
  for (const auto& [name, seen] : seen_) stood += seen.stood > 0.0, beside += seen.beside >= kLong;
  char where[128] = "", out[256];
  if (stood > 0) std::snprintf(where, sizeof(where), " (longest %.0f s, %s at x %.2f y %.2f)", longest->second.stood, longest->first.c_str(), longest->second.at[0], longest->second.at[1]);
  std::snprintf(out, sizeof(out), "belt: %zu items, stood still %d%s, against another item %d\n", seen_.size(), stood, where, beside);
  return out;
}

BeltWatch::Pairs BeltWatch::touching(const srf_simulator::World& world, const std::vector<BeltItem>& items) {
  Pairs out;
  const auto* physics = world.physics();
  if (physics == nullptr || physics->data() == nullptr) return out;
  std::map<int, const std::string*> names;
  for (const auto& item : items) if (const auto* solid = dynamic_cast<const srf_simulator::Solid*>(world.find(item.name))) names[physics->body(solid->body)] = &item.name;
  names.erase(-1);
  std::map<std::pair<int, int>, bool> once;  // 한 짝이 여러 점에서 닿는다
  const auto* model = physics->model();
  const auto* data = physics->data();
  for (int i = 0; i < data->ncon; ++i) {
    const auto [a, b] = std::minmax(model->body_rootid[model->geom_bodyid[data->contact[i].geom1]], model->body_rootid[model->geom_bodyid[data->contact[i].geom2]]);
    if (a != b && names.contains(a) && names.contains(b) && once.emplace(std::pair{a, b}, true).second) out.emplace_back(*names[a], *names[b]);
  }
  return out;
}

}  // namespace openarm_recycling
