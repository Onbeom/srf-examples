#include "engine/picking/robot_picker.hpp"

#include <algorithm>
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

// 물건과 만나는 x: 로봇의 가운데를 비우고 (over: 가운데 너머로 가도 되는 만큼), 손이 닿는 데까지
std::array<double, 2> stretch(const std::string& side, const srf_engine::msgs::Transform& world_from_robot, double over) {
  constexpr double kReach = 0.55, kHand = 0.11;  // m. kHand: 손끝에서 벌린 손의 끝까지
  const double nearest = std::min(0.05, kHand - over);
  const auto front = math::rotate(world_from_robot.rotation, {1.0, 0.0, 0.0});
  const double middle = world_from_robot.translation.x - world_from_robot.translation.y * front.x / front.y;  // 로봇의 앞이 벨트의 가운데 (y = 0) 와 만나는 데
  const bool onward = math::rotate(world_from_robot.rotation, {0.0, side == "left" ? 1.0 : -1.0, 0.0}).x > 0.0;  // 이 팔의 쪽이 벨트가 가는 쪽
  return onward ? std::array{middle + nearest, middle + kReach} : std::array{middle - kReach, middle - nearest};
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

RobotPicker::Room::Room(const ArmModel& model, const openarm_srf::ArmCheck& check, const PlanningScene::Map& map, const Pose& now, const Belt& belt, const std::vector<Bin>& bins, std::array<double, 2> along, const PickStyle& style, const ArmPace& pace, const Joints& ready) : scene(model.scene(map, open_hands(now))), planner(model, check, scene, map, belt, bins, along, style, pace, now, ready) {}

RobotPicker::Side::Side(srf_engine::Context& context, const openarm_srf::ArmsConfig& arms, const std::string& side, const openarm_srf::ArmCheck& check, const srf_engine::msgs::Transform& world_from_robot,
                        const PlanningScene::Map& map, const Pose& now, const Belt& belt, const std::vector<Bin>& bins, ItemSource& source, HandEye* eye, const std::map<std::string, double>& gains, SharedMiddle& middle, const PickStyle& style, const ArmPace& pace, const Joints& ready)
    : model(arms, side, world_from_robot),
      own(model, check, middle.own(map, world_from_robot, side == "left"), now, belt, bins, stretch(side, world_from_robot, 0.0), style, pace, ready),
      whole(middle.half() > 0.0 ? std::make_unique<const Room>(model, check, middle.whole(map, world_from_robot, side == "left"), now, belt, bins, stretch(side, world_from_robot, middle.half()), style, pace, ready) : nullptr),
      client(context, side, model.joints(), pace.most(), sag_of(model, gains)),
      picker(context.name() + " " + side, client, own.planner, source, eye, middle, whole ? &whole->planner : nullptr, style) {}

RobotPicker::RobotPicker(srf_engine::Context& context, const openarm_srf::ArmsConfig& arms, const openarm_srf::ArmCheck& check, const srf_engine::msgs::Transform& world_from_robot, const PlanningScene::Map& map, const Pose& now, const Belt& belt,
                         const std::map<std::string, std::vector<Bin>>& bins, ItemSource& source, const std::map<std::string, HandEye*>& eyes, const std::map<std::string, double>& gains, const PickStyle& style, const ArmPace& pace, const std::map<std::string, Joints>& ready)
    : middle_(style.middle) {
  for (const auto& [side, bins_of] : bins) sides_.push_back(std::make_unique<Side>(context, arms, side, check, world_from_robot, map, now, belt, bins_of, source, eyes.contains(side) ? eyes.at(side) : nullptr, gains, middle_, style, pace, ready.contains(side) ? ready.at(side) : Joints{}));
}

void RobotPicker::start() {
  for (auto& side : sides_) side->picker.start();
}

void RobotPicker::stop() {
  for (auto& side : sides_) side->picker.stop();
}

}  // namespace openarm_recycling
