#include "engine/picking/robot_picker.hpp"

#include <cmath>
#include <stdexcept>

#include "srf_engine/math.hpp"

namespace openarm_recycling {

namespace math = srf_engine::math;
using srf_manipulation::Joints;
using srf_manipulation::PlanningScene;
using srf_manipulation::Pose;

namespace {

Pose open_hands(Pose pose) {
  for (auto& [joint, at] : pose) if (joint.find("finger") != std::string::npos) at = ArmClient::kOpen;
  return pose;
}

// 두 팔은 저마다 제 통 쪽에서만 일한다: 로봇의 앞에서 가운데 너머를 막아 두면 함께 움직여도 서로 안 닿는다
PlanningScene::Map own_half(PlanningScene::Map map, const srf_engine::msgs::Transform& world_from_robot, bool left) {
  constexpr double kGap = 0.015, kFront = 0.14;  // m: 가운데에서 비우는 폭, 이보다 앞에서만 (몸통은 가운데에 있다)
  const auto robot_from_world = math::inverse(world_from_robot);
  std::size_t cell = 0;
  for (int z = 0; z < map.size[2]; ++z) for (int y = 0; y < map.size[1]; ++y) for (int x = 0; x < map.size[0]; ++x, ++cell) {
    const auto at = math::apply(robot_from_world, srf_engine::msgs::Vector3{(map.low[0] + x + 0.5) * map.voxel_size, (map.low[1] + y + 0.5) * map.voxel_size, 0.0});
    if (at.x > kFront && (left ? at.y < kGap : at.y > -kGap)) map.cells[cell] = PlanningScene::Cell::kOccupied;
  }
  return map;
}

// 기다리는 자세: 벨트 위, 제 통 쪽으로 비켜서 물건보다 높이. 지금 자세에서 곧게 갈 수 있는 것 중 가까운 것
Joints wait_pose(const ArmModel& arm, const openarm::ArmCheck& check, const PlanningScene& scene, const Pose& now, const Belt& belt, const Bin& bin, double middle) {
  const Joints from = arm.of(now);
  const double side = bin.x > middle ? 1.0 : -1.0;
  Joints best;
  double shortest = 1e9;
  for (const double tilt : {0.0, 0.35, 0.7}) {
    for (int k = 0; k < 12; ++k) {
      Joints q;
      if (!arm.solve({{middle + side * 0.25, 0.0, belt.top + 0.33}, arm.downward(k * math::kPi / 6, tilt)}, from, q)) continue;
      const double way = Motion::straight(from, q).end();
      if (way >= shortest || !scene.why_invalid(q).empty() || !check.path(arm.joints(), {q}, now).empty()) continue;
      best = std::move(q), shortest = way;
    }
  }
  if (best.empty()) throw std::runtime_error("the " + arm.side() + " arm has no place to wait above the belt");
  return best;
}

// 모터는 게인 × (시킨 자리 − 선 자리) 로 무게를 받친다. model 이 이것보다 오래 산다
ArmClient::Sag sag_of(const ArmModel& model, const std::map<std::string, double>& gains) {
  Joints gain;
  for (const auto& joint : model.joints()) gain.push_back(gains.at(joint));
  return [&model, gain](const Joints& q) {
    auto out = model.weight(q);
    for (std::size_t j = 0; j < out.size(); ++j) out[j] /= -gain[j];
    return out;
  };
}

}  // namespace

RobotPicker::Side::Side(srf_engine::Context& context, const srf_engine::Json& arms, const std::string& side, const std::map<std::string, std::string>& packages, const openarm::ArmCheck& check, const srf_engine::msgs::Transform& world_from_robot,
                        const PlanningScene::Map& map, const Pose& now, const Belt& belt, const Bin& bin, const ItemSource& source, const std::map<std::string, double>& gains)
    : model(arms, side, packages, world_from_robot),
      scene(model.scene(map, open_hands(now))),
      planner(model, check, scene, map, belt, bin, world_from_robot.translation.x, wait_pose(model, check, scene, now, belt, bin, world_from_robot.translation.x), now),
      client(context, side, model.joints(), sag_of(model, gains)),
      picker(context.name() + " " + side, client, planner, source) {}

RobotPicker::RobotPicker(srf_engine::Context& context, const srf_engine::Json& arms, const std::map<std::string, std::string>& packages, const openarm::ArmCheck& check, const srf_engine::msgs::Transform& world_from_robot, const PlanningScene::Map& map, const Pose& now, const Belt& belt,
                         const std::vector<Bin>& bins, const ItemSource& source, const std::map<std::string, double>& gains) {
  for (const auto& bin : bins) {
    const auto at = math::compose(math::inverse(world_from_robot), {{bin.x, bin.y, 0.0}, {}}).translation;
    const bool left = at.y > 0.0;
    sides_.push_back(std::make_unique<Side>(context, arms, left ? "left" : "right", packages, check, world_from_robot, own_half(map, world_from_robot, left), now, belt, bin, source, gains));
  }
}

void RobotPicker::start() {
  for (auto& side : sides_) side->picker.start();
}

void RobotPicker::stop() {
  for (auto& side : sides_) side->picker.stop();
}

}  // namespace openarm_recycling
