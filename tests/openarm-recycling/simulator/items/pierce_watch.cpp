#include "items/pierce_watch.hpp"

#include <algorithm>
#include <stdexcept>

#include "srf_simulator/objects/solid/solid.hpp"
#include "srf_simulator/physics.hpp"

namespace openarm_recycling {

namespace {
// 손가락은 제 몸의 z 로 뻗는다. 손끝에서 low – high (m) 만큼 안쪽인 점들의 가운데
std::array<double, 3> middle(const mjModel& model, int body, double low, double high) {
  std::vector<std::array<double, 3>> points;
  for (int g = model.body_geomadr[body]; g < model.body_geomadr[body] + model.body_geomnum[body]; ++g) {
    if (model.geom_type[g] != mjGEOM_MESH) continue;
    const int mesh = model.geom_dataid[g];
    for (int v = 0; v < model.mesh_vertnum[mesh]; ++v) {
      const float* vertex = model.mesh_vert + 3 * (model.mesh_vertadr[mesh] + v);
      const double own[3] = {vertex[0], vertex[1], vertex[2]};
      auto& at = points.emplace_back();
      mju_rotVecQuat(at.data(), own, model.geom_quat + 4 * g), mju_addTo3(at.data(), model.geom_pos + 3 * g);
    }
  }
  if (points.empty()) throw std::runtime_error("PierceWatch: a finger without a mesh");
  const double tip = (*std::max_element(points.begin(), points.end(), [](const auto& a, const auto& b) { return a[2] < b[2]; }))[2];
  std::array<double, 3> least{1.0, 1.0, tip - high}, most{-1.0, -1.0, tip - low};
  for (const auto& p : points) if (tip - p[2] >= low - 0.004 && tip - p[2] <= high + 0.004) for (std::size_t k = 0; k < 2; ++k) least[k] = std::min(least[k], p[k]), most[k] = std::max(most[k], p[k]);
  return {(least[0] + most[0]) / 2, (least[1] + most[1]) / 2, (least[2] + most[2]) / 2};
}
}  // namespace

void PierceWatch::update(const srf_simulator::World& world, std::vector<LineItem>& items) {
  constexpr double kRaised = 0.06, kReach = 0.3;  // m: 들렸다고 보는 높이 · 이보다 먼 손가락은 안 본다
  const auto* physics = world.physics();
  if (world.time() < next_ || physics == nullptr || physics->data() == nullptr) return;
  next_ = world.time() + kEvery;
  for (auto& one : items) {
    const auto* solid = one.ended.empty() ? dynamic_cast<const srf_simulator::Solid*>(world.find(one.name)) : nullptr;
    if (solid == nullptr || solid->limp_body() == nullptr) continue;
    if (solid->z < belt_top_ + kRaised) {
      if (solid->z > belt_top_ - 0.03 && std::abs(solid->pose.y) < 0.2) one.pierced = false, since_.erase(one.name);  // 벨트에 다시 놓였다. 통으로 가는 것은 아니다
      continue;
    }
    bool through = false;
    for (const int finger : physics->grips()) {
      const double* at = physics->data()->xpos + 3 * finger;
      if (std::hypot(at[0] - solid->pose.x, at[1] - solid->pose.y, at[2] - solid->z) > kReach) continue;
      auto core = cores_.find(finger);
      if (core == cores_.end()) core = cores_.emplace(finger, Core{middle(*physics->model(), finger, 0.008, 0.012), middle(*physics->model(), finger, 0.05, 0.06)}).first;
      std::array<double, 3> from, to;
      mju_mulMatVec3(from.data(), physics->data()->xmat + 9 * finger, core->second.first.data()), mju_addTo3(from.data(), at);
      mju_mulMatVec3(to.data(), physics->data()->xmat + 9 * finger, core->second.second.data()), mju_addTo3(to.data(), at);
      through = through || solid->pierced(from, to);
    }
    if (!through) since_.erase(one.name);
    else if (world.time() - since_.emplace(one.name, world.time()).first->second >= kLong) one.pierced = true;
  }
}

}  // namespace openarm_recycling
