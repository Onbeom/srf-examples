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
  std::atomic<double> last{0.0}, second{0.0};  // 끝 점의 자리 · 둘째 점의 때
  Server controller(context, "left_joint_trajectory_controller/follow_joint_trajectory", [&](auto& handle) {
    FollowJointTrajectoryResult result;
    const int mine = ++sent;  // 새 목표가 앞의 것을 밀어낸다 (진짜 제어기처럼)
    const double told = handle.goal().trajectory.points.back().positions[0];
    last = told;
    if (const auto& points = handle.goal().trajectory.points; points.size() > 1) second = points[1].time_from_start;
    if (told > 11.0) std::this_thread::sleep_for(std::chrono::milliseconds(150));  // 바쁜 컴퓨터: move() 가 기다리는 것보다 늦은 거절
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
  check(arm.move(Motion::straight({0.0}, {12.0})).empty(), "a refusal can come after the client stopped waiting for it");
  wait("a late refusal is told", [&] { return arm.trouble() == "too far"; });
  check(arm.refused_late() && arm.resume() == srf_manipulation::Joints{0.0} && arm.trouble().empty() && !arm.refused_late(), "after a late refusal the arm goes on from where it is told to be");
  check(arm.move(Motion::straight({0.0}, {0.4})).empty(), "the arm goes on after a late refusal");
  stop = true;
  wait("a path that is stopped on its way says why", [&] { return arm.trouble() == "the E-STOP is on"; });
  stop = false;
  check(!arm.refused_late(), "a stopped path is not a refused one");
  check(arm.trouble() == "the E-STOP is on", "the reason stays");
  check(arm.move(Motion::straight({0.0}, {0.3})).empty() && arm.trouble().empty(), "the next path starts clean");
  done = true;
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
  check(arm.trouble().empty(), "a path that arrived is no trouble");

  // 무게의 처짐을 미리 더 시킨다: 처음에는 지금 시키는 자리에서, 끝에서는 다
  ArmClient heavy(context, "left", {"joint"}, 0.0, [](const auto&) { return srf_manipulation::Joints{0.1}; });
  wait("the second client hears the arm", [&] { return context.topics().publish("joint_states", measured), context.topics().publish("left_joint_trajectory_controller/state", now), heavy.ready(); });
  const auto begin = heavy.begin();
  check(heavy.move(Motion::straight(begin, begin)).empty() && std::abs(last) < 1e-6, "the extra command grows from nothing");
  check(heavy.move(Motion::straight(begin, {0.8})).empty() && std::abs(last - 0.9) < 1e-6, "a longer path ends with all of it");
  // 늦게 거절된 길의 처짐은 시킨 적이 없다: 이어 가는 자리는 앞의 길의 끝
  std::this_thread::sleep_for(std::chrono::milliseconds(700));  // 처짐이 다 들어갈 때까지
  now.desired.positions = {0.9};
  wait("the arm stands at the end of the path", [&] { return context.topics().publish("left_joint_trajectory_controller/state", now), std::abs(heavy.resume()[0] - 0.8) < 1e-6; });
  check(heavy.move(Motion::straight({0.8}, {12.0})).empty(), "a path that is refused late");
  wait("the refusal comes", [&] { return !heavy.trouble().empty(); });
  check(std::abs(heavy.resume()[0] - 0.8) < 1e-6, "the next plan starts at the end of the path before");

  // 늦은 팔: 앞서 시키고, 시킨 길과 잰 자리를 견주면 늦음이 나온다
  constexpr double kLag = 0.2;
  Motion ramp;
  for (int k = 0; k <= 40; ++k) ramp.add(k * 0.05, {k * 0.02});  // 0.4 rad/s
  ArmClient late(context, "left", {"joint"}, 0.1);  // 0.1 s 로 알고 있다
  now.desired.positions = {0.0};
  wait("the third client hears the arm", [&] { return context.topics().publish("joint_states", measured), context.topics().publish("left_joint_trajectory_controller/state", now), late.ready(); });
  static_cast<void>(late.begin());
  const double start = late.now() + 0.3;
  check(late.move(ramp, start).empty(), "a path with its start ahead is taken");
  check(second > 0.2 && second < 0.255, "the path is told ahead by the lag, counted from the sending");
  while (late.now() < start + 1.5) measured.position[0] = std::max(0.0, 0.4 * (late.now() - start - (kLag - 0.1))), context.topics().publish("joint_states", measured), std::this_thread::sleep_for(std::chrono::milliseconds(5));
  check(std::abs(late.measured_lag() - kLag) < 0.02, "the lag is measured from the path and the joint states");
  std::puts("ok");
}
