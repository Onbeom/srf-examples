#include "engine/picking/arm_client.hpp"

#include <algorithm>
#include <any>
#include <cmath>
#include <utility>

namespace openarm_recycling {

using srf_manipulation::Joints;

ArmClient::ArmClient(srf_engine::Context& context, const std::string& side, std::vector<std::string> joints, Sag sag)
    : context_(context),
      joints_(std::move(joints)),
      finger_("openarm_" + side + "_finger_joint1"),
      arm_(context, side + "_joint_trajectory_controller/follow_joint_trajectory"),
      gripper_(context, side + "_gripper_controller/follow_joint_trajectory"),
      weight_(sag ? std::move(sag) : [n = joints_.size()](const Joints&) { return Joints(n, 0.0); }),
      sag_(joints_.size(), 0.0),
      sent_sag_(joints_.size(), 0.0) {
  joint_states_ = context.topics().subscribe<srf_engine::msgs::JointState>("joint_states", [this](const srf_engine::msgs::JointState& state) {
    const std::lock_guard lock(mutex_);
    for (std::size_t i = 0; i < state.name.size() && i < state.position.size(); ++i) pose_[state.name[i]] = state.position[i];
  });
  arm_state_ = context.topics().subscribe<State>(side + "_joint_trajectory_controller/state", [this](const State& state) {
    const std::lock_guard lock(mutex_);
    state_ = state;
  });
}

bool ArmClient::ready() const {
  const std::lock_guard lock(mutex_);
  return state_.desired.positions.size() == joints_.size() && pose_.contains(finger_) && std::all_of(joints_.begin(), joints_.end(), [&](const auto& joint) { return pose_.contains(joint); });
}

std::map<std::string, double> ArmClient::pose() const {
  const std::lock_guard lock(mutex_);
  return pose_;
}

Joints ArmClient::begin() {
  const std::lock_guard lock(mutex_);
  Joints out{state_.desired.positions.begin(), state_.desired.positions.end()};
  sent_sag_ = weight_(out);
  for (auto& sag : sent_sag_) sag = -sag;  // 아직 아무것도 더하지 않았다
  return out;
}

double ArmClient::finger() const {
  const std::lock_guard lock(mutex_);
  return pose_.at(finger_);
}

void ArmClient::measure_sag() {
  const std::lock_guard lock(mutex_);
  sag_.assign(state_.error.positions.begin(), state_.error.positions.end());
  const auto known = weight_({state_.actual.positions.begin(), state_.actual.positions.end()});
  for (std::size_t j = 0; j < sag_.size(); ++j) sag_[j] -= known[j];
}

std::string ArmClient::move(const Motion& motion) {
  constexpr double kFirst = 0.15;  // s: 첫 점. 제어기는 시킨 자리에서 첫 점까지 곧게 잇는다
  constexpr double kBlend = 0.6;   // s: 새로 잰 처짐으로 옮겨 가는 시간
  constexpr double kSpeed = 0.9;   // rad/s: 제어기는 잰 자리에서 첫 점까지의 빠르기도 본다. 처진 만큼이 더 들어 있다
  const auto measured = pose();
  Goal goal;
  goal.trajectory.joint_names = joints_;
  for (std::size_t k = 0; k < motion.points.size(); ++k) {
    const double t = motion.times[k];
    srf_engine::msgs::control::JointTrajectoryPoint point;
    point.positions = motion.points[k];
    const auto known = weight_(motion.points[k]);
    double soonest = kFirst;
    for (std::size_t j = 0; j < joints_.size(); ++j) {
      point.positions[j] += known[j] + sent_sag_[j] + (sag_[j] - sent_sag_[j]) * std::min(1.0, t / kBlend);
      soonest = std::max(soonest, std::abs(point.positions[j] - measured.at(joints_[j])) / kSpeed);
    }
    if (goal.trajectory.points.empty() && t < soonest && k + 1 < motion.points.size()) continue;
    point.time_from_start = goal.trajectory.points.empty() ? std::max(t, soonest) : t;
    goal.trajectory.points.push_back(std::move(point));
  }
  auto why = send(arm_, goal, &going_);
  replaced_ = !why.empty();
  if (why.empty()) for (std::size_t j = 0; j < joints_.size(); ++j) sent_sag_[j] += (sag_[j] - sent_sag_[j]) * std::min(1.0, motion.end() / kBlend);
  return why;
}

std::string ArmClient::grip(double opening) {
  constexpr double kSpeed = 0.085;  // m/s. 제어기의 한계는 0.1
  Goal goal;
  goal.trajectory.joint_names = {finger_};
  srf_engine::msgs::control::JointTrajectoryPoint point;
  point.positions = {opening}, point.time_from_start = std::max(0.1, std::abs(opening - finger()) / kSpeed);
  goal.trajectory.points = {point};
  return send(gripper_, goal);
}

std::string ArmClient::trouble() const {
  using srf_engine::GoalStatus;
  if (going_ == nullptr || going_->status() == GoalStatus::Accepted || going_->status() == GoalStatus::Succeeded) return {};
  const auto ended = going_->result();
  // shortcut: 내 새 길에 밀려난 것을 code 로 가른다. tests/openarm 의 ArmGoals 가 오면 그것을 쓴다
  const auto* result = std::any_cast<srf_engine::msgs::control::FollowJointTrajectoryResult>(&ended.result);
  if (replaced_ && ended.status == GoalStatus::Canceled && result != nullptr && result->error_code == srf_engine::msgs::control::FollowJointTrajectoryResult::INVALID_GOAL) return {};
  return why_ended(ended);
}

std::string ArmClient::send(Client& client, const Goal& goal, Handle* going) {
  const auto handle = client.send_goal(goal);
  if (!handle->accepted()) return "the controller takes no goals";
  const auto early = handle->result(0.05);  // 거절은 바로 온다. 길이 받아들여지면 끝날 때까지 안 온다
  if (early.status != srf_engine::GoalStatus::Accepted && early.status != srf_engine::GoalStatus::Succeeded) return why_ended(early);
  if (going != nullptr) *going = handle;
  return {};
}

std::string ArmClient::why_ended(const srf_engine::ActionResult& ended) {
  const auto* result = std::any_cast<srf_engine::msgs::control::FollowJointTrajectoryResult>(&ended.result);
  return result != nullptr && !result->error_string.empty() ? result->error_string : "the goal ended without a reason";
}

}  // namespace openarm_recycling
