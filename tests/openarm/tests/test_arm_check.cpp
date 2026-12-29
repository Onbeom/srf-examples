// 진짜 로봇의 모양 (URDF 의 collision 메시) 으로: 닿는 길은 막고, 평소의 길은 막지 않는다. ./run-tests.sh
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "engine/arm_check.hpp"
#include "srf_engine/app_config.hpp"
#include "test_framework.hpp"

namespace {

using srf_manipulation::Pose;

struct Setup {
  srf_engine::AppConfig config = srf_engine::AppConfig::load(std::getenv("OPENARM_CONFIG") != nullptr ? std::getenv("OPENARM_CONFIG") : "artifacts/tests.yaml");
  srf_engine::Json arms = config.config("arms").value();
  openarm::ArmCheck check{arms, config.packages()};
  std::vector<openarm_srf::Joint> joints = openarm_srf::openarm_joints(openarm::text_of(arms, "urdf", config.packages()));
};
Setup& robot() {
  static Setup setup;
  return setup;
}
Pose hanging(Pose change = {}) {
  Pose pose;
  for (const auto& joint : robot().joints) pose[joint.name] = 0.0;
  for (const auto& [name, value] : change) pose[name] = value;
  return pose;
}
std::string go(const Pose& from, const Pose& to) {
  std::vector<std::string> names;
  std::vector<double> point;
  for (const auto& [name, value] : to) names.push_back(name), point.push_back(value);
  return robot().check.path(names, {point}, from);
}

}  // namespace

SRF_TEST(arm_check_lets_the_usual_ways_pass) {
  const auto why = go(hanging(), {{"openarm_left_joint4", 1.6}, {"openarm_left_finger_joint1", 0.04}});
  CHECK_EQ(std::string(), why);
  CHECK_EQ(std::string(), go(hanging(), {{"openarm_right_joint4", 1.6}}));
  CHECK_EQ(std::string(), go(hanging({{"openarm_left_joint4", 1.4}, {"openarm_right_joint4", 1.4}}), {{"openarm_left_joint1", -0.4}}));
  CHECK_EQ(std::string(), go(hanging({{"openarm_left_joint4", 1.8}, {"openarm_right_joint4", 1.8}}), {{"openarm_left_joint2", -0.5}, {"openarm_left_joint7", 0.6}}));
  // 위팔은 늘 몸통 가까이에서 돈다: 바깥으로 벌린 채 돌리는 것은 막지 않는다
  CHECK_EQ(std::string(), go(hanging({{"openarm_left_joint2", -0.6}, {"openarm_left_joint4", 1.0}}), {{"openarm_left_joint3", 0.6}}));
  CHECK_EQ(std::string(), go(hanging({{"openarm_left_joint2", -0.6}, {"openarm_left_joint4", 1.0}}), {{"openarm_left_joint3", -0.6}}));
}

SRF_TEST(arm_check_refuses_the_other_arm_and_the_body) {
  const auto bent = hanging({{"openarm_left_joint4", 1.57}, {"openarm_right_joint4", 1.57}});
  // 위팔을 제 축으로 돌리면 굽은 아래팔이 안쪽으로 눕는다: 한쪽은 다른 팔 쪽이다
  const auto one = go(bent, {{"openarm_left_joint3", 1.5}}), other = go(bent, {{"openarm_left_joint3", -1.5}});
  const auto& hit = one.empty() ? other : one;
  CHECK(!hit.empty());
  CHECK(hit.find("collision: ") == 0 && hit.find("openarm_left_") != std::string::npos);
  std::printf("  [%s] [%s]\n", one.c_str(), other.c_str());
}

SRF_TEST(arm_check_does_not_guess) {
  auto pose = hanging();
  pose["openarm_right_joint3"] = std::nan("");
  CHECK(go(pose, {{"openarm_left_joint4", 1.0}}).find("openarm_right_joint3") != std::string::npos);
  pose.erase("openarm_right_joint3");
  CHECK(!go(pose, {{"openarm_left_joint4", 1.0}}).empty());
}

// 빠르게 다가가면 더 일찍 선다: 멈추라고 한 뒤에도 팔은 제 무게로 더 간다 (시뮬레이터에서 0.9 rad/s 둘이 12 mm 틈을 다 썼다)
SRF_TEST(arm_check_guard_stops_fast_arms_earlier) {
  const auto turned = [](double a_cycle) {  // 두 팔을 마주 돌릴 때 선 자리 (rad)
    const auto guard = robot().check.guard(robot().joints);
    double turn = 0.0;
    for (bool first = true; turn < 1.0; turn += a_cycle, first = false) {
      std::vector<double> at;
      for (const auto& joint : robot().joints) at.push_back(joint.name.ends_with("joint4") ? 1.5 : joint.name == "openarm_left_joint3" ? turn : joint.name == "openarm_right_joint3" ? -turn : 0.0);
      if (!guard(at, at, first).empty()) break;
    }
    return turn;
  };
  const double slow = turned(0.0005), fast = turned(0.01);  // 0.05 · 1 rad/s
  std::printf("  [%.3f] [%.3f]\n", slow, fast);
  CHECK(slow > 0.1 && slow < 0.3 && fast < slow - 0.03 && fast > slow - 0.07);
}

// 따로 보면 되는 두 길을 함께 가면 부딪힌다: 길을 볼 때는 다른 팔이 서 있다고 봤다
SRF_TEST(arm_check_guard_stops_two_arms_that_go_together) {
  const auto guard = robot().check.guard(robot().joints);
  std::vector<double> at(robot().joints.size(), 0.0);
  const auto set = [&](const std::string& name, double value) {
    for (std::size_t i = 0; i < at.size(); ++i)
      if (robot().joints[i].name == name) at[i] = value;
  };
  set("openarm_left_joint4", 1.57), set("openarm_right_joint4", 1.57);
  CHECK_EQ(std::string(), guard(at, at, true));
  std::string why[2];
  for (const int way : {0, 1}) {
    const double sign = way == 0 ? 1.0 : -1.0;
    (void)guard(at, at, true);
    for (double turn = 0.0; turn < 1.5 && why[way].empty(); turn += 0.01) {
      set("openarm_left_joint3", sign * turn), set("openarm_right_joint3", -sign * turn);
      why[way] = guard(at, at, false);
    }
    set("openarm_left_joint3", 0.0), set("openarm_right_joint3", 0.0);
  }
  std::printf("  [%s] [%s]\n", why[0].c_str(), why[1].c_str());
  const auto& hit = why[0].empty() ? why[1] : why[0];
  CHECK(hit.find("left") != std::string::npos && hit.find("right") != std::string::npos);
}
