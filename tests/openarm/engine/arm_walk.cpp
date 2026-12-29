#include "engine/arm_walk.hpp"

#include <utility>

namespace openarm {
namespace {

// 다른 손가락은 모터가 없고 첫 손가락을 따라간다 (URDF 의 mimic)
srf_manipulation::Pose with_fingers(srf_manipulation::Pose pose) {
  for (const char* side : {"openarm_left_", "openarm_right_", "openarm_"}) {
    if (const auto at = pose.find(std::string(side) + "finger_joint1"); at != pose.end()) pose[std::string(side) + "finger_joint2"] = at->second;
  }
  return pose;
}

}  // namespace

ArmWalk::ArmWalk(const srf_manipulation::SelfCollision& body, srf_manipulation::Pose now, double nearer) : body_(&body), nearer_(nearer), at_(with_fingers(std::move(now))) { watch_.emplace(body, at_, nearer); }

srf_manipulation::Pose ArmWalk::with(const std::vector<std::string>& names, const std::vector<double>& positions) const {
  auto to = at_;
  for (std::size_t i = 0; i < names.size(); ++i) to[names[i]] = positions[i];
  return with_fingers(std::move(to));
}

std::string ArmWalk::at(const std::vector<std::string>& names, const std::vector<double>& positions) const {
  if (positions.size() != names.size()) return "a point has not one value for each joint";
  auto trial = *watch_;
  const auto why = trial.step(with(names, positions));
  return why.empty() ? why : "collision: " + why;
}

void ArmWalk::restart(const std::vector<std::string>& names, const std::vector<double>& positions) {
  at_ = with(names, positions);
  watch_.emplace(*body_, at_, nearer_);
}

void ArmWalk::coming(const std::vector<std::string>& names, const std::vector<double>& positions) {
  for (std::size_t i = 0; i < names.size() && i < positions.size(); ++i) coming_[names[i]] = positions[i];
}

std::string ArmWalk::meets(const std::vector<std::string>& names, const std::vector<double>& positions) const {
  if (positions.size() != names.size()) return "a point has not one value for each joint";
  auto to = at_;
  for (const auto& [name, position] : coming_) to[name] = position;
  for (std::size_t i = 0; i < names.size(); ++i) to[names[i]] = positions[i];
  auto trial = *watch_;
  const auto why = trial.step(with_fingers(std::move(to)));
  return why.empty() ? why : "collision: " + why;
}

std::string ArmWalk::step(const std::vector<std::string>& names, const std::vector<double>& positions) {
  if (positions.size() != names.size()) return "a point has not one value for each joint";
  auto to = with(names, positions);
  auto trial = *watch_;  // 가다가 막히면 앞의 자리로
  if (const auto why = srf_manipulation::SelfCollision::along(trial, at_, to); !why.empty()) return "collision: " + why;
  at_ = std::move(to);
  watch_.emplace(std::move(trial));
  return {};
}

}  // namespace openarm
