#include "engine/picking/arm_client.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace openarm_recycling {

using srf_manipulation::Joints;

ArmClient::ArmClient(srf_engine::Context& context, const std::string& side, std::vector<std::string> joints, double lag, Sag sag)
    : context_(context),
      joints_(std::move(joints)),
      finger_("openarm_" + side + "_finger_joint1"),
      arm_(context, side + "_joint_trajectory_controller", joints_),
      gripper_(context, side + "_gripper_controller", {finger_}),
      lag_(lag),
      weight_(sag ? std::move(sag) : [n = joints_.size()](const Joints&) { return Joints(n, 0.0); }),
      sag_(joints_.size(), 0.0) {
  hold(sag_, sag_);
  last_path_ = path_;
  joint_states_ = context.topics().subscribe<srf_engine::msgs::JointState>("joint_states", [this](const srf_engine::msgs::JointState& state) {
    const std::lock_guard lock(mutex_);
    for (std::size_t i = 0; i < state.name.size() && i < state.position.size(); ++i) pose_[state.name[i]] = state.position[i];
    follow_lag();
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

void ArmClient::hold(Joints at, Joints sag) {
  path_ = {};
  path_.plan.add(0.0, std::move(at));
  path_.before = path_.after = std::move(sag);
}

Joints ArmClient::begin() {
  const std::lock_guard lock(mutex_);
  Joints out{state_.desired.positions.begin(), state_.desired.positions.end()};
  auto none = weight_(out);
  for (auto& sag : none) sag = -sag;  // 아직 아무것도 더하지 않았다
  hold(out, std::move(none));
  return out;
}

double ArmClient::finger() const {
  const std::lock_guard lock(mutex_);
  return pose_.at(finger_);
}

void ArmClient::measure_sag() {
  const std::lock_guard lock(mutex_);
  const double now = context_.now(), t = now - path_.sent - lag_;  // 팔은 lag 앞에 시킨 것을 하고 있다
  if (t < path_.first) return;  // 앞의 길에서 넘어오는 중이다
  const auto planned = path_.plan.at(now - path_.begin);
  sag_ = path_.sag(t);
  for (std::size_t j = 0; j < sag_.size(); ++j) sag_[j] += planned[j] - pose_.at(joints_[j]);
}

void ArmClient::follow_lag() {
  constexpr double kStep = 0.02;  // s: 빠르기를 재는 사이
  const double now = context_.now(), t = now - path_.sent - lag_, at = now - path_.begin;
  if (t < path_.first + kStep || t > path_.last - kStep) return;
  const auto planned = path_.plan.at(at), before = path_.plan.at(at - kStep), after = path_.plan.at(at + kStep), sag = path_.sag(t);
  for (std::size_t j = 0; j < joints_.size(); ++j) {
    const double speed = (after[j] - before[j]) / (2 * kStep);
    lag_moved_ += speed * speed;
    lag_off_ += speed * (planned[j] + sag[j] - path_.after[j] - pose_.at(joints_[j]));
  }
}

double ArmClient::measured_lag() const {
  const std::lock_guard lock(mutex_);
  return lag_moved_ > 0.0 ? lag_ + lag_off_ / lag_moved_ : 0.0;
}

std::string ArmClient::move(const Motion& motion, double begin) {
  constexpr double kFirst = 0.15;  // s: 첫 점. 제어기는 시킨 자리에서 첫 점까지 곧게 잇는다
  constexpr double kSpeed = 0.9;   // rad/s: 제어기는 잰 자리에서 첫 점까지의 빠르기도 본다. 처진 만큼이 더 들어 있다
  const auto measured = pose();
  SentPath path{motion, begin, now(), 0.0, 0.0, {}, sag_};
  path.before = path_.sag(path.sent - path_.sent);
  const double ahead = path.sent + lag_ - begin;  // s: 지금 시키는 것이 길의 어디인가
  path.last = std::max(0.0, motion.end() - ahead);
  openarm::ArmGoals::Goal goal;
  goal.trajectory.joint_names = joints_;
  for (std::size_t k = 0; k < motion.points.size(); ++k) {
    const double t = motion.times[k] - ahead;
    srf_engine::msgs::control::JointTrajectoryPoint point;
    point.positions = motion.points[k];
    const auto known = weight_(motion.points[k]), sag = path.sag(t);
    double soonest = kFirst;
    for (std::size_t j = 0; j < joints_.size(); ++j) {
      point.positions[j] += known[j] + sag[j];
      soonest = std::max(soonest, std::abs(point.positions[j] - measured.at(joints_[j])) / kSpeed);
    }
    if (goal.trajectory.points.empty() && t < soonest && k + 1 < motion.points.size()) continue;
    point.time_from_start = goal.trajectory.points.empty() ? std::max(t, soonest) : t;
    goal.trajectory.points.push_back(std::move(point));
  }
  path.first = goal.trajectory.points.front().time_from_start;
  static_cast<void>(trouble());  // 앞의 길이 끊긴 까닭을 이 길의 답으로 읽지 않게
  const auto handle = arm_.client().send_goal(goal);
  if (!handle->accepted()) return "the arm did not take the goal";
  static_cast<void>(handle->result(0.05));  // 거절은 바로 온다. 길이 받아들여지면 끝날 때까지 안 온다
  arm_.add(handle);
  auto why = arm_.refused();
  if (why.empty()) why = arm_.trouble();  // 로봇이 서 있다
  if (why.empty()) trouble_.clear(), refused_late_ = false;
  const std::lock_guard lock(mutex_);
  if (why.empty()) last_path_ = std::exchange(path_, std::move(path));
  return why;
}

std::string ArmClient::grip(double opening) {
  constexpr double kSpeed = 0.085;  // m/s. 제어기의 한계는 0.1
  gripper_.forget();  // 앞의 손짓이 어떻게 끝났든 이것을 시킨다
  return gripper_.step({opening}, std::max(0.1, std::abs(opening - finger()) / kSpeed));
}

const std::string& ArmClient::trouble() {
  if (trouble_.empty()) trouble_ = arm_.trouble();
  if (trouble_.empty()) trouble_ = arm_.refused(), refused_late_ = !trouble_.empty();
  return trouble_;
}

Joints ArmClient::resume() {
  const std::lock_guard lock(mutex_);
  if (refused_late_) path_ = last_path_;
  trouble_.clear(), refused_late_ = false;
  Joints out{state_.desired.positions.begin(), state_.desired.positions.end()};
  auto sag = path_.sag(context_.now() - path_.sent);
  const auto known = weight_(out);
  for (std::size_t j = 0; j < out.size(); ++j) out[j] -= known[j] + sag[j];
  hold(out, std::move(sag));
  return out;
}

}  // namespace openarm_recycling
