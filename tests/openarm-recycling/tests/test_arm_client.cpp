// 팔의 길이 끊기면 까닭이 남는다: 새 길에 밀린 것 · 다 간 것은 까닭이 아니다. 제어기는 흉내다 (팔의 모델이 없어도 돈다)
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <thread>

#include "engine/picking/arm_client.hpp"
#include "srf_engine/action/action_server.hpp"

using namespace openarm_recycling;
using namespace srf_engine::msgs::control;

namespace {
void check(bool ok, const char* what) {
  if (!ok) std::fprintf(stderr, "failed: %s\n", what), std::exit(1);
}

template <class Done>
void wait(const char* what, Done done) {
  const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (!done()) {
    check(std::chrono::steady_clock::now() < end, what);
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
}
}  // namespace

int main() {
  srf_engine::Context context;
  std::atomic<bool> stop{false}, done{false};
  using Server = srf_engine::ActionServer<FollowJointTrajectoryGoal, FollowJointTrajectoryFeedback, FollowJointTrajectoryResult>;
  std::atomic<int> sent{0};
  std::atomic<double> last{0.0};
  Server controller(context, "left_joint_trajectory_controller/follow_joint_trajectory", [&](auto& handle) {
    FollowJointTrajectoryResult result;
    const int mine = ++sent;  // 새 목표가 앞의 것을 밀어낸다 (진짜 제어기처럼)
    const double told = handle.goal().trajectory.points.back().positions[0];
    last = told;
    if (told > 9.0) std::this_thread::sleep_for(std::chrono::milliseconds(20));  // 진짜 제어기는 새 길을 보기 전에 앞의 것을 끝낸다
    if (told > 9.0) return result.error_code = FollowJointTrajectoryResult::INVALID_TRAJECTORY, result.error_string = "too far", handle.abort(), result;
    while (!done && !stop && sent == mine) std::this_thread::sleep_for(std::chrono::milliseconds(2));
    if (stop) result.error_string = "the E-STOP is on", handle.abort();
    if (sent != mine) result.error_code = FollowJointTrajectoryResult::INVALID_GOAL, result.error_string = "replaced", handle.request_cancel();
    return result;
  }, {}, 2);
  ArmClient arm(context, "left", {"joint"});
  srf_engine::msgs::JointState measured;
  measured.name = {"joint", "openarm_left_finger_joint1"}, measured.position = {0.0, 0.0};
  JointTrajectoryControllerState now;
  now.desired.positions = {0.0};
  wait("the client hears the arm", [&] { return context.topics().publish("joint_states", measured), context.topics().publish("left_joint_trajectory_controller/state", now), arm.ready(); });

  check(arm.trouble().empty(), "no path, no trouble");
  check(arm.move(Motion::straight({0.0}, {10.0})) == "too far", "a refusal comes back at once");
  check(arm.trouble().empty(), "a refused path is not a stopped one");
  check(arm.move(Motion::straight({0.0}, {0.5})).empty() && arm.trouble().empty(), "a path on its way is no trouble");
  check(arm.move(Motion::straight({0.0}, {0.4})).empty(), "a second path is taken");
  check(arm.move(Motion::straight({0.0}, {10.0})) == "too far", "a third path is refused while the second is on its way");
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
  check(arm.trouble().empty(), "a path that my own next one pushed out is not a stopped one");
  check(arm.move(Motion::straight({0.0}, {0.4})).empty(), "the arm goes on after a refusal");
  stop = true;
  wait("a path that is stopped on its way says why", [&] { return arm.trouble() == "the E-STOP is on"; });
  stop = false;
  check(arm.trouble() == "the E-STOP is on", "the reason stays");
  check(arm.move(Motion::straight({0.0}, {0.3})).empty() && arm.trouble().empty(), "the next path starts clean");
  done = true;
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
  check(arm.trouble().empty(), "a path that arrived is no trouble");

  // 무게의 처짐을 미리 더 시킨다: 처음에는 지금 시키는 자리에서, 끝에서는 다
  ArmClient heavy(context, "left", {"joint"}, [](const auto&) { return srf_manipulation::Joints{0.1}; });
  wait("the second client hears the arm", [&] { return context.topics().publish("joint_states", measured), context.topics().publish("left_joint_trajectory_controller/state", now), heavy.ready(); });
  const auto begin = heavy.begin();
  check(heavy.move(Motion::straight(begin, begin)).empty() && std::abs(last) < 1e-6, "the extra command grows from nothing");
  check(heavy.move(Motion::straight(begin, {0.8})).empty() && std::abs(last - 0.9) < 1e-6, "a longer path ends with all of it");
  std::puts("ok");
}
