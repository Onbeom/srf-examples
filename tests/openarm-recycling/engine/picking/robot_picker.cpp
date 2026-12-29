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

// 물건과 만나는 x: 로봇의 가운데를 비우고, 손이 닿는 데까지
std::array<double, 2> stretch(const std::string& side, const srf_engine::msgs::Transform& world_from_robot) {
  constexpr double kSide = 0.05, kReach = 0.55;  // m
  const double middle = world_from_robot.translation.x;
  const bool onward = math::rotate(world_from_robot.rotation, {0.0, side == "left" ? 1.0 : -1.0, 0.0}).x > 0.0;  // 이 팔의 쪽이 벨트가 가는 쪽
  return onward ? std::array{middle + kSide, middle + kReach} : std::array{middle - kReach, middle - kSide};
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
                        const PlanningScene::Map& map, const Pose& now, const Belt& belt, const std::vector<Bin>& bins, ItemSource& source, const std::map<std::string, double>& gains, double lag)
    : model(arms, side, packages, world_from_robot),
      scene(model.scene(map, open_hands(now))),
      planner(model, check, scene, map, belt, bins, stretch(side, world_from_robot), now),
      client(context, side, model.joints(), lag, sag_of(model, gains)),
      picker(context.name() + " " + side, client, planner, source) {}

RobotPicker::RobotPicker(srf_engine::Context& context, const srf_engine::Json& arms, const std::map<std::string, std::string>& packages, const openarm::ArmCheck& check, const srf_engine::msgs::Transform& world_from_robot, const PlanningScene::Map& map, const Pose& now, const Belt& belt,
                         const std::map<std::string, std::vector<Bin>>& bins, ItemSource& source, const std::map<std::string, double>& gains, double lag) {
  for (const auto& [side, own] : bins) sides_.push_back(std::make_unique<Side>(context, arms, side, packages, check, world_from_robot, own_half(map, world_from_robot, side == "left"), now, belt, own, source, gains, lag));
}

void RobotPicker::start() {
  for (auto& side : sides_) side->picker.start();
}

void RobotPicker::stop() {
  for (auto& side : sides_) side->picker.stop();
}

}  // namespace openarm_recycling
