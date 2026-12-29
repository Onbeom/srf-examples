#include "viz/core/planned_arm.hpp"

#include <algorithm>
#include <any>
#include <cmath>
#include <exception>
#include <map>
#include <numbers>
#include <utility>

namespace openarm {
namespace {

constexpr double kPlanSpeed = 0.5, kDetourSpeed = 0.35;  // rad/s. 돌아가는 길은 몸 곁을 지난다: 빠를수록 팔이 시킨 자리에서 뒤처진다

std::string planner_name(const std::string& controller) { return controller + "_planner"; }

// 점들을 곧게 잇는 궤적. 점마다 천천히 떠나고 천천히 선다: 덜컥 서면 팔이 흔들려 몸에 다가간다. 화면이 손의 길을 그리도록 잘게 나눈다
srf_engine::msgs::control::JointTrajectory timed(const std::vector<std::string>& joints, std::vector<double> from, const std::vector<std::vector<double>>& points) {
  srf_engine::msgs::control::JointTrajectory out;
  out.joint_names = joints;
  double at = 0.0;
  for (const auto& to : points) {
    double most = 0.0;
    for (std::size_t i = 0; i < to.size(); ++i) most = std::max(most, std::abs(to[i] - from[i]));
    const int steps = std::max(1, static_cast<int>(std::ceil(most / 0.05)));
    for (int k = 1; k <= steps; ++k) {
      auto& point = out.points.emplace_back();
      for (std::size_t i = 0; i < to.size(); ++i) point.positions.push_back(from[i] + (to[i] - from[i]) * (1.0 - std::cos(std::numbers::pi * k / steps)) / 2.0);
      point.time_from_start = at + std::max(most / kDetourSpeed, 0.1) * k / steps;
    }
    at = out.points.back().time_from_start;
    from = to;
  }
  return out;
}

}  // namespace

std::vector<srf_engine::Remapping> PlannedArm::remappings(const std::string& controller) {
  std::vector<srf_engine::Remapping> out;
  for (const std::string from : {srf_manipulation::PLAN_ACTION, "moveit/planner_list", srf_manipulation::PLANNER_QUERY_SERVICE}) out.push_back({from, controller + "/" + from, planner_name(controller)});
  return out;
}

PlannedArm::PlannedArm(srf_engine::Context& context, const std::string& name, const ArmsConfig::Controller& controller, const std::string& root_frame) : app_(srf_engine::net::app_id(context.id())), goals_(context, name, controller.joints) {
  if (controller.tip.empty()) return;
  planner_ = std::make_unique<srf_manipulation::MoveItPlannerNode>(context, planner_name(name), std::map<std::string, srf_engine::ParamValue>{
      {"base_link", root_frame}, {"tip_link", controller.tip}, {"joint_names", controller.joints}, {"gripper_joint", std::string()},
      {"max_joint_speed", kPlanSpeed}, {"cartesian_speed", 0.1}});  // 슬라이더와 같은 빠르기, 팔 쪽 한계의 반
  planning_ = std::make_unique<Planning>(context, name + "/" + srf_manipulation::PLAN_ACTION);
}

PlannedArm::Plan PlannedArm::plan(const srf_manipulation::PlanGoal& goal) {
  const auto handle = planning_->send_goal(goal, {}, app_);  // 이 App 안의 노드에게: rpc 의 대상은 팔이다
  const auto outcome = handle->result(10.0);
  const auto* planned = std::any_cast<srf_manipulation::PlanResult>(&outcome.result);
  if (planned == nullptr) return {.trajectory = {}, .error = "the planner did not answer"};
  if (planned->error_code != srf_manipulation::PlanResult::NONE) return {.trajectory = {}, .error = planned->error_msg};
  return {.trajectory = planned->trajectory, .straight = planned->cartesian, .error = {}};
}

void PlannedArm::avoid(Plan& plan, const ArmCheck& check, const srf_manipulation::PlanGoal& goal, srf_manipulation::Pose now) const {
  const auto& joints = goals_.joints();
  for (std::size_t i = 0; i < joints.size(); ++i) now[joints[i]] = goal.start[i];
  std::vector<std::vector<double>> way;
  for (const auto& point : plan.trajectory.points) way.push_back(point.positions);
  const auto why = check.path(plan.trajectory.joint_names, way, now);
  if (why.empty()) return;
  const auto detour = plan.straight ? std::vector<std::vector<double>>{} : check.around(joints, goal.request.joint_goal, now);  // 곧은 길을 달라고 했으면 돌아가지 않는다
  if (detour.empty()) plan.error = why;
  else plan.trajectory = timed(joints, goal.start, detour);
}

void PlannedArm::keep(std::int64_t id, srf_engine::msgs::control::JointTrajectory trajectory) {
  plan_ = id, trajectory_ = std::move(trajectory);
  trajectory_.header = {};  // 0 = 받는 대로 시작
}

std::string PlannedArm::execute(std::int64_t id, std::int64_t token) {
  if (plan_ == 0 || id != plan_) return "this plan is gone, plan again";
  if (going()) return "the arm is still going";
  plan_ = 0;
  ArmGoals::Goal goal;
  goal.trajectory = std::move(trajectory_);
  ArmGoals::Handle handle;
  try {
    handle = goals_.client().send_goal(goal);
  } catch (...) {  // 답이 늦었을 뿐 이미 받았을 수 있다. 핸들이 없으면 watch() 가 못 세운다
    try {
      goals_.client().cancel_all_goals();
    } catch (const std::exception&) {
    }
    throw;
  }
  if (!handle->accepted()) return "the arm did not take the goal";
  goals_.add(handle);
  run_ = handle, run_token_ = token;
  return {};
}

bool PlannedArm::going() const { return run_ && run_->status() == srf_engine::GoalStatus::Accepted; }

std::optional<PlannedArm::Ended> PlannedArm::take_ended() {
  if (!run_ || going()) return std::nullopt;
  Ended ended;
  if (run_->status() != srf_engine::GoalStatus::Succeeded) ended.error = ArmGoals::why_ended(*run_);
  goals_.remove(run_);
  run_.reset();
  return ended;
}

void PlannedArm::watch(std::int64_t token, bool alive) {
  if (!run_ || (run_token_ == token && alive)) return;
  if (!going()) {
    goals_.remove(run_);
    run_.reset();
    return;
  }
  try {
    run_->cancel();
  } catch (const std::exception&) {  // 하나가 안 되어도 나머지는 세운다
  }
}

}  // namespace openarm
