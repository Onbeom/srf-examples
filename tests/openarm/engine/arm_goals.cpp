#include "engine/arm_goals.hpp"

#include <algorithm>
#include <any>
#include <exception>

namespace openarm {
namespace {

using srf_engine::GoalStatus;

// 끝났다는 것이 어떻게 끝났는지보다 먼저 온다
bool told(ArmGoals::Handle::element_type& handle) {
  const auto outcome = handle.result(0.0);
  return std::any_cast<ArmGoals::Result>(&outcome.result) != nullptr;
}

bool ended(ArmGoals::Handle::element_type& handle, GoalStatus status, int code) {
  if (handle.status() != status) return false;
  const auto outcome = handle.result(0.0);
  const auto* result = std::any_cast<ArmGoals::Result>(&outcome.result);
  return result != nullptr && result->error_code == code;
}

// 내 다음 걸음이 대신해서 끝났나. 누가 취소한 것 (멈추기) 도 상태는 같은 Canceled 지만 제어기가 code 를 다르게 적는다
bool replaced(ArmGoals::Handle::element_type& handle) { return ended(handle, GoalStatus::Canceled, ArmGoals::Result::INVALID_GOAL); }

}  // namespace

ArmGoals::ArmGoals(srf_engine::Context& context, const std::string& controller, std::vector<std::string> joints)
    : context_(context), joints_(std::move(joints)), client_(context, controller + "/follow_joint_trajectory") {}

bool ArmGoals::has_arm() const { return !context_.services().owners(client_.name() + "/send_goal").empty(); }

std::string ArmGoals::why_ended(Handle::element_type& handle) {
  const auto outcome = handle.result(0.0);
  const auto* result = std::any_cast<Result>(&outcome.result);
  if (result != nullptr && !result->error_string.empty()) return result->error_string;
  return handle.status() == GoalStatus::Canceled ? "canceled" : "the goal failed";
}

std::string ArmGoals::trouble() {
  const auto newest = running_.empty() ? Handle{} : running_.back();
  std::string why;
  std::erase_if(running_, [&why, &newest](const Handle& handle) {
    const auto status = handle->status();
    if (status == GoalStatus::Accepted || !told(*handle) || ended(*handle, GoalStatus::Aborted, Result::INVALID_TRAJECTORY)) return false;  // 거절은 refused() 가 말한다: 답은 아무 때나 온다
    if (status != GoalStatus::Succeeded && (handle == newest || !replaced(*handle))) why = why_ended(*handle);
    return true;
  });
  return why;
}

std::string ArmGoals::refused() {
  for (auto at = running_.rbegin(); at != running_.rend(); ++at) {
    if (!ended(**at, GoalStatus::Aborted, Result::INVALID_TRAJECTORY)) continue;
    auto why = why_ended(**at);
    const auto end = at.base();  // 이 걸음까지. 그 앞의 것 가운데 이 걸음이 대신한 것도 함께 잊는다
    running_.erase(std::remove_if(running_.begin(), end, [](const Handle& handle) { return replaced(*handle) || ended(*handle, GoalStatus::Aborted, Result::INVALID_TRAJECTORY); }), end);
    return why;
  }
  return {};
}

std::string ArmGoals::step(std::vector<double> positions, double seconds) {
  if (auto why = trouble(); !why.empty()) return why;
  if (full()) return "the controller of the arm does not answer";
  Goal goal;
  goal.trajectory.joint_names = joints_;
  goal.trajectory.points.resize(1);
  goal.trajectory.points[0].positions = std::move(positions);
  goal.trajectory.points[0].time_from_start = seconds;
  auto handle = client_.send_goal(goal);
  if (!handle->accepted()) return "the arm did not take the goal";
  running_.push_back(std::move(handle));
  return {};
}

void ArmGoals::add(Handle handle) { running_.push_back(std::move(handle)); }

void ArmGoals::remove(const Handle& handle) { std::erase(running_, handle); }

void ArmGoals::cancel() {
  for (const auto& handle : running_) {
    if (handle->status() != GoalStatus::Accepted) continue;
    try {
      handle->cancel();
    } catch (const std::exception&) {
    }
  }
  running_.clear();
}

}  // namespace openarm
