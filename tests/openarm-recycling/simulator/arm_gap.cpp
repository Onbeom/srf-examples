#include "arm_gap.hpp"

#include <algorithm>
#include <cstdio>

namespace openarm_recycling {

void ArmGap::update(const srf_simulator::World& world) {
  const auto* physics = world.physics();
  if (world.time() < next_ || physics == nullptr || physics->model() == nullptr) return;
  next_ = world.time() + kEvery;
  const auto* model = physics->model();
  if (model != model_) {
    model_ = model;
    for (auto& [name, robot] : robots_) robot.left.clear(), robot.right.clear();
    for (int g = 0; g < model->ngeom; ++g) {
      const char* text = mj_id2name(model, mjOBJ_BODY, model->geom_bodyid[g]);
      const std::string body = text != nullptr ? text : "";
      const auto left = body.find("openarm_left_"), right = body.find("openarm_right_");
      if ((left == std::string::npos && right == std::string::npos) || (model->geom_contype[g] | model->geom_conaffinity[g]) == 0) continue;
      if (body.ends_with("_link0") || body.ends_with("_link1") || body.ends_with("_link2")) continue;  // 어깨끼리의 거리는 늘 같다 (62 mm)
      auto& robot = robots_[body.substr(0, std::min(left, right))];
      (left < right ? robot.left : robot.right).push_back(g);
    }
  }
  for (auto& [name, robot] : robots_) {
    double now = kFar;
    for (const int a : robot.left) for (const int b : robot.right) now = std::min(now, static_cast<double>(mj_geomDistance(model, physics->data(), a, b, now, nullptr)));
    robot.least = std::min(robot.least, now), robot.touching += now <= 0.0;
  }
}

std::string ArmGap::report() const {
  std::string out;
  for (const auto& [name, robot] : robots_) {
    char line[128];
    std::snprintf(line, sizeof(line), "%sarms: smallest distance %.1f mm, touching %d (shapes %zu, %zu)\n", name.c_str(), robot.least * 1000.0, robot.touching, robot.left.size(), robot.right.size());
    out += line;
  }
  return out;
}

}  // namespace openarm_recycling
