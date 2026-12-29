#pragma once
// 팔 하나의 궤적 제어기에 잇달아 보내는 목표: 새 걸음이 앞의 것을 대신한다. 화면의 슬라이더 (viz/core/arm_teleop.hpp) 와 폰 (engine/nodes/iphone_imu_arm_teleop_node.hpp) 이 같이 쓴다. 스레드에 안전하지 않다
#include <deque>
#include <string>
#include <utility>
#include <vector>

#include "srf_engine/action/action_client.hpp"
#include "srf_engine/context.hpp"
#include "srf_engine/msgs/control_msgs.hpp"

namespace openarm {

class ArmGoals {
 public:
  using Goal = srf_engine::msgs::control::FollowJointTrajectoryGoal;
  using Result = srf_engine::msgs::control::FollowJointTrajectoryResult;
  using Client = srf_engine::ActionClient<Goal, srf_engine::msgs::control::FollowJointTrajectoryFeedback, Result>;
  using Handle = decltype(std::declval<Client>().send_goal(Goal{}));

  ArmGoals(srf_engine::Context& context, const std::string& controller, std::vector<std::string> joints);

  [[nodiscard]] const std::vector<std::string>& joints() const { return joints_; }
  [[nodiscard]] Client& client() { return client_; }
  [[nodiscard]] bool has_arm() const;  // 이 제어기를 가진 App 이 붙어 있나

  // 있는 자리에서 positions 까지 seconds 동안 곧게. 빈 글, 또는 보내지 않은 까닭: 누가 팔을 세웠거나 (E-STOP · 멈추기), 다른 쪽이 팔을 가져갔다
  [[nodiscard]] std::string step(std::vector<double> positions, double seconds);
  [[nodiscard]] std::string trouble();             // 앞의 걸음들이 어떻게 끝났나: step() 이 거절할 까닭. 끝난 것은 잊는다. 거절된 걸음은 refused() 가 말한다
  [[nodiscard]] std::string refused();             // 그 궤적만 안 된다고 (충돌 · 한계) 거절된 걸음의 까닭. 그 걸음은 잊는다: 부른 쪽이 다른 걸음을 보내 볼 때만 부른다
  [[nodiscard]] bool full() const { return running_.size() >= kUnanswered; }
  void add(Handle handle);                         // 밖에서 보낸 것도 걸음과 같이 센다
  void remove(const Handle& handle);
  void forget() { running_.clear(); }              // 앞의 것이 어떻게 끝났는지 묻지 않는다
  void cancel();                                   // 가는 중인 것을 세운다. 못 닿은 것은 넘어간다: 이 App 이 끊긴 것이면 팔이 스스로 세운다
  [[nodiscard]] static std::string why_ended(Handle::element_type& handle);

 private:
  static constexpr std::size_t kUnanswered = 3;  // 이만큼 쌓였으면 제어기가 답하지 않는 것이다: 더 보내면 줄을 섰다가 늦게 움직인다

  srf_engine::Context& context_;
  std::vector<std::string> joints_;
  Client client_;
  std::deque<Handle> running_;  // 보내고 아직 안 끝난 것, 오래된 것부터
};

}  // namespace openarm
