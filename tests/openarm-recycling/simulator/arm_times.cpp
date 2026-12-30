#include "arm_times.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numeric>

namespace openarm_recycling {

namespace {
constexpr double kMoves = 0.05;  // rad/s: 이보다 빠른 관절이 있으면 움직인다

const char* name_of(Doing doing) {
  switch (doing) {
    case Doing::Goes: return "goes";
    case Doing::Descends: return "descends";
    case Doing::Closes: return "closes";
    case Doing::Lifts: return "lifts";
    case Doing::Carries: return "carries";
    case Doing::LetsGo: return "lets go";
    case Doing::Returns: return "returns";
    case Doing::Plans: return "plans";
    case Doing::Keeps: return "waits to leave";
    case Doing::NoItem: return "no item of its kinds";
    case Doing::OtherArm: return "the other arm";
    case Doing::TooWide: return "too wide";
    case Doing::NoWay: return "no way";
  }
  return "";
}
}  // namespace

void ArmTimes::update(const srf_simulator::robots::ArmRobot& robot, const RobotPicker& picker) {
  auto& seen = robots_[robot.name];
  const auto names = robot.arm_joints();
  const auto speed = robot.arm_state().velocity;
  std::size_t moving = 0;
  for (std::size_t i = 0; i < picker.arms(); ++i) {
    const auto& arm = picker.arm(i);
    const auto side = arm.name().substr(arm.name().rfind(' ') + 1);
    bool moves = false;
    for (std::size_t j = 0; j < names.size() && j < speed.size(); ++j) moves |= names[j].find(side + "_joint") != std::string::npos && std::abs(speed[j]) > kMoves;
    if (moves) moving += i + 1;
    else ++seen.standing[side][arm.doing()];
    ++seen.doing[side][arm.doing()];
  }
  ++seen.moving.at(moving);
}

std::string ArmTimes::report() const {
  std::string out;
  for (const auto& [name, robot] : robots_) {
    const double all = std::accumulate(robot.moving.begin(), robot.moving.end(), 0.0) / 100.0;
    char text[160];
    std::snprintf(text, sizeof(text), "%s arms: both move %.0f %% of the time, one %.0f %%, none %.0f %%", name.c_str(), robot.moving[3] / all, (robot.moving[1] + robot.moving[2]) / all, robot.moving[0] / all);
    out += text;
    const auto list = [&](const auto& sides, const char* title) {
      for (const auto& [side, reasons] : sides) {
        out += " | " + side + title;
        for (const auto& [doing, steps] : reasons) std::snprintf(text, sizeof(text), " %s %.1f %%,", name_of(doing), steps / all), out += text;
        out.pop_back();
      }
    };
    list(robot.standing, " stands:"), list(robot.doing, " in all:");
    out += "\n";
  }
  return out;
}

}  // namespace openarm_recycling
