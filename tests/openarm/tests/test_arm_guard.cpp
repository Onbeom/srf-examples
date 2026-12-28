// 문지기: 보내도 되는 궤적은 지나가고, 하나라도 어긋나면 까닭과 함께 막는다
#include <cmath>
#include <functional>
#include <limits>
#include <cstdio>
#include <string>
#include <vector>

#include "engine/arm_guard.hpp"
#include "test_framework.hpp"

using srf_engine::msgs::control::FollowJointTrajectoryGoal;

namespace {

const std::vector<std::string> kJoints{"elbow", "finger"};

const std::string kFake = "<ros2_control name=\"a\" type=\"system\"><hardware><plugin>mock_components/GenericSystem</plugin></hardware></ros2_control>";

void feed(openarm::ArmGuard& guard, double elbow = 0.0, double now = 10.0, const std::string& hardware = kFake) {
  guard.set_description(R"(<robot name="r"><link name="world"/><link name="a"/><link name="b"/><link name="c"/>
    <joint name="elbow" type="revolute"><parent link="world"/><child link="a"/><axis xyz="0 0 1"/><limit lower="0" upper="2.4" effort="1" velocity="20"/></joint>
    <joint name="finger" type="prismatic"><parent link="a"/><child link="b"/><axis xyz="1 0 0"/><limit lower="0" upper="0.044" effort="1" velocity="20"/></joint>
    <joint name="plate" type="fixed"><parent link="b"/><child link="c"/></joint>)" + hardware + "</robot>");
  srf_engine::msgs::JointState state;
  state.name = {"finger", "elbow"};
  state.position = {0.0, elbow};
  guard.set_joints(state, now);
}
FollowJointTrajectoryGoal good() {
  FollowJointTrajectoryGoal goal;
  goal.trajectory.joint_names = kJoints;
  goal.trajectory.points = {{{0.5, 0.02}, {0.2, 0.0}, {}, {}, 1.0}, {{1.0, 0.04}, {0.0, 0.0}, {}, {}, 2.0}};
  return goal;
}
std::string refused(const std::function<void(FollowJointTrajectoryGoal&)>& change, double elbow = 0.0) {
  openarm::ArmGuard guard({1.0, 0.1, 1.0});
  feed(guard, elbow);
  auto goal = good();
  change(goal);
  return guard.check(goal, kJoints, 10.5);
}
bool says(const std::string& why, const std::string& part) {
  if (why.find(part) != std::string::npos) return true;
  std::fprintf(stderr, "expected '%s' in '%s'\n", part.c_str(), why.c_str());
  return false;
}

}  // namespace

SRF_TEST(guard_lets_a_gentle_trajectory_pass) {
  CHECK_EQ(std::string(), refused([](auto&) {}));
  CHECK_EQ(std::string(), refused([](auto& g) { g.trajectory.points = {{{0.0, 0.0}, {}, {}, {}, 0.0}, {{0.9, 0.0}, {}, {}, {}, 1.0}}; }));
  CHECK_EQ(std::string(), refused([](auto& g) { std::swap(g.trajectory.joint_names[0], g.trajectory.joint_names[1]); g.trajectory.points = {{{0.02, 0.5}, {}, {}, {}, 1.0}}; }));  // 순서는 달라도 된다
}

SRF_TEST(guard_refuses_before_it_knows_the_robot) {
  openarm::ArmGuard guard({1.0, 0.1, 1.0});
  CHECK(says(guard.check(good(), kJoints, 10.0), "robot_description"));
  feed(guard);
  CHECK(says(guard.check(good(), kJoints, 11.5), "joint_states"));  // 1 초 넘게 소식이 없다
  CHECK_EQ(std::string(), guard.check(good(), kJoints, 10.9));
  guard.set_description("<robot");
  CHECK(says(guard.check(good(), kJoints, 10.5), "robot_description"));
}

SRF_TEST(guard_moves_only_fake_hardware) {
  const std::string real = "<ros2_control name=\"b\" type=\"system\"><hardware><plugin>openarm_hardware/OpenArm_v10HW</plugin></hardware></ros2_control>";
  for (const auto& hardware : {std::string(), real, kFake + real, real + "<!-- <plugin>mock_components/GenericSystem</plugin> -->"}) {
    openarm::ArmGuard guard({1.0, 0.1, 1.0});
    feed(guard, 0.0, 10.0, hardware);
    CHECK(says(guard.check(good(), kJoints, 10.5), "without fake hardware"));
    feed(guard);
    CHECK(says(guard.check(good(), kJoints, 10.5), "without fake hardware"));  // 진짜를 본 뒤에는 가짜가 와도
  }
  openarm::ArmGuard guard({1.0, 0.1, 1.0});
  feed(guard, 0.0, 10.0, kFake + kFake);
  CHECK_EQ(std::string(), guard.check(good(), kJoints, 10.5));
}

SRF_TEST(guard_refuses_wrong_joints) {
  CHECK(says(refused([](auto& g) { g.trajectory.joint_names[1] = "elbow"; }), "each of the 2 joints"));
  CHECK(says(refused([](auto& g) { g.trajectory.joint_names[1] = "other"; }), "each of the 2 joints"));
  CHECK(says(refused([](auto& g) { g.trajectory.joint_names.pop_back(); }), "each of the 2 joints"));
  openarm::ArmGuard guard({1.0, 0.1, 1.0});
  feed(guard);
  auto goal = good();
  goal.trajectory.joint_names = {"elbow", "plate"};
  CHECK(says(guard.check(goal, {"elbow", "plate"}, 10.5), "not a moving joint"));
}

SRF_TEST(guard_refuses_broken_numbers) {
  const double nan = std::nan(""), inf = std::numeric_limits<double>::infinity();
  CHECK(says(refused([&](auto& g) { g.trajectory.points[1].positions[0] = nan; }), "not a number"));
  CHECK(says(refused([&](auto& g) { g.trajectory.points[0].velocities[1] = inf; }), "not a number"));
  CHECK(says(refused([&](auto& g) { g.goal_tolerance = {{"elbow", nan, 0, 0}}; }), "not a number"));
  CHECK(says(refused([&](auto& g) { g.trajectory.points[1].time_from_start = nan; }), "time_from_start"));
  CHECK(says(refused([](auto& g) { g.trajectory.points[1].time_from_start = 1.0; }), "time_from_start"));
  CHECK(says(refused([](auto& g) { g.trajectory.points[0].time_from_start = -1.0; }), "time_from_start"));
  CHECK(says(refused([](auto& g) { g.trajectory.points[1].positions.pop_back(); }), "1 positions"));
  CHECK(says(refused([](auto& g) { g.trajectory.points[1].velocities.pop_back(); }), "1 values"));
  CHECK(says(refused([](auto& g) { g.trajectory.points.clear(); }), "no points"));
  CHECK(says(refused([](auto& g) { g.trajectory.header.stamp = 5.0; }), "stamp"));
}

SRF_TEST(guard_refuses_beyond_the_limits) {
  CHECK(says(refused([](auto& g) { g.trajectory.points = {{{2.5, 0.0}, {}, {}, {}, 10.0}}; }), "outside"));
  CHECK(says(refused([](auto& g) { g.trajectory.points = {{{-0.1, 0.0}, {}, {}, {}, 10.0}}; }), "outside"));
  // 점은 모두 한계 안인데 그 사이의 곡선이 넘는다
  CHECK(says(refused([](auto& g) { g.trajectory.points = {{{2.35, 0.0}, {0.9, 0.0}, {}, {}, 5.0}, {{2.35, 0.0}, {0.0, 0.0}, {}, {}, 6.0}}; }), "outside"));
  // 한계 밖에 있던 관절은 안으로 돌아올 수 있고, 더 나갈 수는 없다
  CHECK_EQ(std::string(), refused([](auto& g) { g.trajectory.points = {{{2.0, 0.0}, {}, {}, {}, 2.0}}; }, 2.6));
  CHECK(says(refused([](auto& g) { g.trajectory.points = {{{2.7, 0.0}, {}, {}, {}, 2.0}}; }, 2.6), "outside"));
}

SRF_TEST(guard_refuses_jumps_and_speed) {
  CHECK(says(refused([](auto& g) { g.trajectory.points = {{{1.0, 0.0}, {}, {}, {}, 0.5}}; }), "faster"));             // 지금 자세에서 크게 튄다
  CHECK(says(refused([](auto& g) { g.trajectory.points = {{{0.3, 0.0}, {}, {}, {}, 0.0}, {{0.3, 0.0}, {}, {}, {}, 1.0}}; }), "point at 0 s"));
  CHECK(says(refused([](auto& g) { g.trajectory.points = {{{0.0, 0.04}, {}, {}, {}, 0.2}}; }), "faster"));             // 손가락은 0.1 m/s
  CHECK(says(refused([](auto& g) { g.trajectory.points = {{{0.9, 0.0}, {0.0, 0.0}, {}, {}, 1.0}}; }), "faster"));      // 평균 0.9 지만 멈췄다 멈추면 가운데가 1.35
  CHECK(says(refused([](auto& g) { g.trajectory.points = {{{0.6, 0.0}, {0.0, 0.0}, {0.0, 0.0}, {}, 1.0}}; }), "faster"));  // 5 차는 1.875 배
  CHECK(says(refused([](auto& g) { g.trajectory.points[1].velocities[0] = 0.5; }), "stand still"));
}
