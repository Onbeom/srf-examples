#include "engine/arm_guard.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <set>

#include "srf_engine/urdf.hpp"

namespace openarm {
namespace {

constexpr double kLongest = 600.0;        // 초
constexpr double kPositionSlack = 0.002;  // rad · m: 한계에 딱 붙은 자세 (0 으로 닫은 손가락)
constexpr double kStartSlack = 0.02;      // rad · m: 0 초의 점이 지금 자세와 달라도 되는 만큼

template <class... Args>
std::string text(const char* format, Args... args) {
  char line[256];
  std::snprintf(line, sizeof line, format, args...);
  return line;
}

bool finite(const std::vector<double>& values) {
  return std::all_of(values.begin(), values.end(), [](double value) { return std::isfinite(value); });
}

struct End {
  double p = 0.0, v = 0.0, a = 0.0;
};

// 두 점 사이를 제어기의 splines 처럼 잇는 다항식 (t 의 오름차순 계수)
std::array<double, 6> spline(const End& from, const End& to, double T, bool quintic) {
  const double d = to.p - from.p;
  if (!quintic) return {from.p, from.v, (3 * d / T - 2 * from.v - to.v) / T, (-2 * d / T + from.v + to.v) / (T * T), 0.0, 0.0};
  return {from.p, from.v, from.a / 2, (20 * d / T - 8 * to.v - 12 * from.v - (3 * from.a - to.a) * T) / (2 * T * T),
          (-30 * d / T + 14 * to.v + 16 * from.v + (3 * from.a - 2 * to.a) * T) / (2 * T * T * T), (12 * d / T - 6 * (to.v + from.v) + (to.a - from.a) * T) / (2 * T * T * T * T)};
}

// ros2_control 의 하드웨어가 하나도 빠짐없이 가짜인가. 애매하면 진짜로 본다
bool fake_hardware(const std::string& urdf) {
  const auto count = [&urdf](const std::string& word) {
    std::size_t found = 0;
    for (auto at = urdf.find(word); at != std::string::npos; at = urdf.find(word, at + word.size())) ++found;
    return found;
  };
  const auto fake = count("<plugin>mock_components/GenericSystem</plugin>");
  return fake > 0 && fake == count("<plugin") && fake == count("<ros2_control");
}

}  // namespace

void ArmGuard::set_description(const std::string& urdf) {
  std::map<std::string, Joint> joints;
  try {
    for (const auto& joint : srf_engine::parse_urdf(urdf).joints) {
      if (joint.movable()) joints[joint.name] = {joint.type == "prismatic", joint.has_limits && joint.type != "continuous", joint.lower, joint.upper};
    }
  } catch (const srf_engine::UrdfError& error) {
    std::fprintf(stderr, "[openarm] robot_description: %s\n", error.what());
  }
  std::lock_guard<std::mutex> lock(mutex_);
  joints_ = std::move(joints);
  real_ = real_ || !fake_hardware(urdf);
}

void ArmGuard::set_joints(const srf_engine::msgs::JointState& state, double now) {
  std::lock_guard<std::mutex> lock(mutex_);
  for (std::size_t i = 0; i < std::min(state.name.size(), state.position.size()); ++i) states_[state.name[i]] = {state.position[i], now};
}

std::string ArmGuard::check(const srf_engine::msgs::control::FollowJointTrajectoryGoal& goal, const std::vector<std::string>& joints, double now) const {
  const auto& names = goal.trajectory.joint_names;
  const auto& points = goal.trajectory.points;
  if (std::set<std::string>(names.begin(), names.end()) != std::set<std::string>(joints.begin(), joints.end()) || names.size() != joints.size()) return text("the goal must name each of the %zu joints of this controller once", joints.size());
  if (points.empty()) return "the trajectory has no points";
  if (goal.trajectory.header.stamp != 0.0) return "header.stamp must be 0 (start now)";
  if (!std::isfinite(goal.goal_time_tolerance)) return "goal_time_tolerance is not a number";
  for (const auto* tolerances : {&goal.path_tolerance, &goal.goal_tolerance}) {
    for (const auto& tolerance : *tolerances) {
      if (!finite({tolerance.position, tolerance.velocity, tolerance.acceleration})) return "a tolerance is not a number";
    }
  }
  double before = 0.0;
  for (std::size_t k = 0; k < points.size(); ++k) {
    const auto& point = points[k];
    const double time = point.time_from_start;
    if (!std::isfinite(time) || time < 0.0 || time > kLongest || (k > 0 && time - before < 0.001)) return text("point %zu: time_from_start must grow and be at most %.0f s", k, kLongest);
    before = time;
    if (point.positions.size() != names.size()) return text("point %zu: %zu positions for %zu joints", k, point.positions.size(), names.size());
    for (const auto* values : {&point.velocities, &point.accelerations, &point.effort}) {
      if (!values->empty() && values->size() != names.size()) return text("point %zu: %zu values for %zu joints", k, values->size(), names.size());
    }
    for (const auto* values : {&point.positions, &point.velocities, &point.accelerations, &point.effort}) {
      if (!finite(*values)) return text("point %zu: a value is not a number", k);
    }
  }

  std::lock_guard<std::mutex> lock(mutex_);
  if (joints_.empty()) return "no robot_description yet";
  if (real_) return "a robot_description without fake hardware was seen: this App only moves fake arms (use_fake_hardware:=true). Start it again when only fake arms run";
  for (std::size_t j = 0; j < names.size(); ++j) {
    const char* name = names[j].c_str();
    const auto joint = joints_.find(names[j]);
    if (joint == joints_.end()) return text("%s is not a moving joint of the robot", name);
    const auto state = states_.find(names[j]);
    if (state == states_.end() || !(now - state->second.at <= options_.state_timeout) || !std::isfinite(state->second.position)) return text("%s: no joint_states in the last %.1f s", name, options_.state_timeout);
    const char* unit = joint->second.linear ? "m" : "rad";
    const double fastest = joint->second.linear ? options_.max_m_per_s : options_.max_rad_per_s;

    End from{state->second.position, 0.0, 0.0};
    double began = 0.0;
    for (std::size_t k = 0; k < points.size(); ++k) {
      const auto& point = points[k];
      const End to{point.positions[j], point.velocities.empty() ? 0.0 : point.velocities[j], point.accelerations.empty() ? 0.0 : point.accelerations[j]};
      const double T = point.time_from_start - began;
      if (T <= 0.0) {  // 0 초의 점: 지금 자세여야 한다
        if (std::abs(to.p - from.p) > kStartSlack) return text("%s: the point at 0 s is %.3f %s away from where the joint is", name, std::abs(to.p - from.p), unit);
      } else {
        // 제어기는 두 점 모두에 속도가 있으면 3 차, 가속도까지 있으면 5 차, 아니면 곧게 잇는다. 첫 구간은 상태에 무엇이 있느냐에 달려 있어 모두 본다
        const auto linear = spline({from.p, (to.p - from.p) / T, 0.0}, {to.p, (to.p - from.p) / T, 0.0}, T, false);
        std::vector<std::array<double, 6>> ways{linear};
        if (!point.velocities.empty()) ways.push_back(spline(from, to, T, false));
        if (!point.velocities.empty() && !point.accelerations.empty()) ways.push_back(spline(from, to, T, true));
        for (const auto& c : ways) {
          for (int step = 1; step <= 50; ++step) {
            const double t = T * step / 50;
            const double p = c[0] + t * (c[1] + t * (c[2] + t * (c[3] + t * (c[4] + t * c[5]))));
            const double v = c[1] + t * (2 * c[2] + t * (3 * c[3] + t * (4 * c[4] + t * 5 * c[5])));
            // 이미 한계 밖에 있으면 더 나가지만 않으면 된다 (되돌아올 수 있게)
            if (joint->second.limited && (p < std::min(joint->second.lower, from.p) - kPositionSlack || p > std::max(joint->second.upper, from.p) + kPositionSlack)) {
              return text("%s: %.3f %s at %.2f s is outside %.3f..%.3f", name, p, unit, began + t, joint->second.lower, joint->second.upper);
            }
            if (std::abs(v) > fastest * 1.001) return text("%s: %.2f %s/s at %.2f s is faster than %.2f", name, std::abs(v), unit, began + t, fastest);
          }
        }
      }
      if (std::abs(to.v) > fastest * 1.001) return text("%s: %.2f %s/s at %.2f s is faster than %.2f", name, std::abs(to.v), unit, point.time_from_start, fastest);
      from = to;
      began = point.time_from_start;
    }
    // 마지막 점에 속도가 있으면 멈추지 않는다: 0 이어야 한다
    if (!points.back().velocities.empty() && std::abs(points.back().velocities[j]) > 1e-3) return text("%s: the last point must stand still", name);
  }
  return {};
}

}  // namespace openarm
