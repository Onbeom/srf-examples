#include "hand_watch.hpp"

#include <cmath>
#include <cstdio>

#include "srf_engine/math.hpp"
#include "srf_simulator/objects/solid/solid.hpp"
#include "srf_simulator/physics.hpp"

namespace openarm_recycling {

void HandWatch::update(double time, const std::vector<BeltItem>& items, const std::set<std::string>& touched) {
  for (const auto& item : items) {
    auto& seen = seen_[item.name];
    if (touched.contains(item.name)) seen.touched = true, seen.at = time;
    const double up = std::abs(srf_engine::math::rotate(item.center.rotation, {0.0, 0.0, 1.0}).z);
    if (up > 0.95) seen.stood = true;
    if (up < 0.5 && seen.stood && !seen.fell) seen.fell = true, seen.pushed_over = time - seen.at < kSoon;
  }
}

std::string HandWatch::report() const {
  int touched = 0, fell = 0, pushed = 0;
  for (const auto& [name, seen] : seen_) touched += seen.touched, fell += seen.fell, pushed += seen.pushed_over;
  char out[128];
  std::snprintf(out, sizeof(out), "hands: touched %d items before closing, %d of them fell over (%d items fell over in all)\n", touched, pushed, fell);
  return out;
}

std::set<std::string> HandWatch::touched(const srf_simulator::World& world, const std::vector<BeltItem>& items) {
  std::set<std::string> out;
  const auto* physics = world.physics();
  if (physics == nullptr || physics->data() == nullptr) return out;
  const auto* model = physics->model();
  const auto* data = physics->data();
  std::map<int, const std::string*> names;
  for (const auto& item : items) if (const auto* solid = dynamic_cast<const srf_simulator::Solid*>(world.find(item.name))) names[physics->body(solid->body)] = &item.name;
  names.erase(-1);
  const auto open_hand = [&](int body) {  // 이 몸이 벌린 손의 것인가
    const char* text = mj_id2name(model, mjOBJ_BODY, body);
    const std::string name = text != nullptr ? text : "";
    for (const std::string side : {"openarm_left_", "openarm_right_"}) {
      const auto at = name.find(side);
      if (at == std::string::npos || (name.find("finger") == std::string::npos && name.find("hand") == std::string::npos)) continue;
      const int joint = physics->joint(name.substr(0, at) + side + "finger_joint1");
      return joint >= 0 && data->qpos[model->jnt_qposadr[joint]] > 0.043;  // 다 벌리면 0.044
    }
    return false;
  };
  for (int i = 0; i < data->ncon; ++i) {
    const int a = model->geom_bodyid[data->contact[i].geom1], b = model->geom_bodyid[data->contact[i].geom2];
    const int one = model->body_rootid[a], other = model->body_rootid[b];  // 무른 물건은 몸이 여럿이다
    if (names.contains(one) && open_hand(b)) out.insert(*names[one]);
    if (names.contains(other) && open_hand(a)) out.insert(*names[other]);
  }
  return out;
}

}  // namespace openarm_recycling
