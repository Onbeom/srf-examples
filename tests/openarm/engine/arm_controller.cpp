#include "engine/arm_controller.hpp"

#include <algorithm>
#include <cmath>

#include "openarm_srf/trajectory_check.hpp"

namespace openarm {

std::string ArmController::refusal(const srf_engine::msgs::control::FollowJointTrajectoryGoal& goal) const {
  const auto now = device_.state();
  if (auto why = openarm_srf::check_trajectory(goal, joints(), device_.joints(), now); !why.empty()) return why;
  srf_manipulation::Pose at;
  for (std::size_t i = 0; i < now.size(); ++i) at[device_.joints()[i].name] = now[i].position;
  std::vector<std::vector<double>> points;
  for (const auto& point : goal.trajectory.points) points.push_back(point.positions);
  return check_.path(goal.trajectory.joint_names, points, at);
}

std::string ArmController::stopped() const {
  if (!device_.is_active()) return "the arms have no torque: the node openarm is not active";
  if (!device_.e_stop_level()) return {};
  const auto why = device_.stopped_by();
  return why.empty() ? "the E-STOP is on" : "the arms stopped by themselves: " + why;
}

std::vector<double> ArmController::held(const std::vector<double>& measured) const {
  auto out = measured;
  const auto told = device_.held();
  for (std::size_t i = 0; i < device_.joints().size(); ++i) {
    const auto mine = std::find(joints().begin(), joints().end(), device_.joints()[i].name);
    if (mine != joints().end() && std::isfinite(told[i])) out[static_cast<std::size_t>(mine - joints().begin())] = told[i];
  }
  return out;
}

}  // namespace openarm
