#include "arm_load.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace openarm_recycling {

void ArmLoad::update(const srf_simulator::robots::ArmRobot& robot, const std::map<std::string, double>& most) {
  auto& seen = robots_[robot.name];
  const auto names = robot.arm_joints();
  const auto effort = robot.arm_state().effort;
  double now = 0.0;
  for (std::size_t j = 0; j < names.size() && j < effort.size(); ++j) {
    const auto limit = most.find(names[j]);
    if (limit == most.end() || names[j].find("finger") != std::string::npos) continue;
    const double part = std::abs(effort[j]) / limit->second;
    now = std::max(now, part);
    if (part > seen.highest) seen.highest = part, seen.joint = names[j];
  }
  ++seen.steps, seen.high += now > kHigh;
}

std::string ArmLoad::report() const {
  std::string out;
  for (const auto& [name, robot] : robots_) {
    char line[160];
    std::snprintf(line, sizeof(line), "%s motors: at most %.0f %% of the torque limit (%s), above %.0f %% for %.2f %% of the time\n", name.c_str(), 100.0 * robot.highest, robot.joint.c_str(), 100.0 * kHigh, 100.0 * static_cast<double>(robot.high) / static_cast<double>(std::max(1L, robot.steps)));
    out += line;
  }
  return out;
}

}  // namespace openarm_recycling
