#pragma once
// 팔 하나와 그 그리퍼에게 시킨다: tests/openarm 의 궤적 제어기의 액션으로만 (한계 · 빠르기 · 충돌은 거기서 본다), 상태는 그 토픽으로
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "engine/picking/motion.hpp"
#include "srf_engine/action/action_client.hpp"
#include "srf_engine/context.hpp"
#include "srf_engine/msgs/control_msgs.hpp"
#include "srf_engine/topic/subscription.hpp"

namespace openarm_recycling {

class ArmClient {
 public:
  static constexpr double kOpen = 0.044;  // m: 손가락 하나가 다 벌린 자리

  ArmClient(srf_engine::Context& context, const std::string& side, std::vector<std::string> joints);  // side: left · right

  [[nodiscard]] double now() const { return context_.now(); }
  [[nodiscard]] bool ready() const;                          // 두 제어기와 모든 관절의 소식이 왔다
  [[nodiscard]] std::map<std::string, double> pose() const;  // 로봇의 모든 관절 (잰 것)
  [[nodiscard]] srf_manipulation::Joints commanded() const;  // 제어기가 지금 시키는 자리
  [[nodiscard]] double finger() const;                       // m: 손가락이 있는 자리 (잰 것)

  // 처짐 = 시킨 자리 − 잰 자리 (무게와 늦음). 지금의 처짐을 재어 두면 뒤에 보내는 길이 그만큼 더 시킨다
  void measure_sag();
  // 빈 글, 또는 제어기가 거절한 까닭
  std::string move(const Motion& motion);
  // 마지막에 보낸 길이 도중에 끊긴 까닭 (E-STOP · 스스로 선 것). 가는 중이거나 다 갔으면 빈 글
  [[nodiscard]] std::string trouble() const;
  std::string grip(double opening);

 private:
  using Goal = srf_engine::msgs::control::FollowJointTrajectoryGoal;
  using Client = srf_engine::ActionClient<Goal, srf_engine::msgs::control::FollowJointTrajectoryFeedback, srf_engine::msgs::control::FollowJointTrajectoryResult>;
  using State = srf_engine::msgs::control::JointTrajectoryControllerState;
  using Handle = std::shared_ptr<srf_engine::ClientGoalHandle<Goal, srf_engine::msgs::control::FollowJointTrajectoryFeedback, srf_engine::msgs::control::FollowJointTrajectoryResult>>;
  static std::string send(Client& client, const Goal& goal, Handle* going = nullptr);  // going: 받아들여진 goal 을 둔다
  static std::string why_ended(const srf_engine::ActionResult& result);

  srf_engine::Context& context_;
  const std::vector<std::string> joints_;
  const std::string finger_;
  Client arm_, gripper_;
  Handle going_;           // 받아들여진 마지막 길
  bool replaced_ = false;  // 그 뒤에 보낸 길이 거절됐다: 제어기는 새 길을 보기 전에 앞의 것부터 그만둔다
  mutable std::mutex mutex_;
  std::map<std::string, double> pose_;
  State state_;
  srf_manipulation::Joints sag_, sent_sag_;  // 잰 처짐 · 마지막에 보낸 점에 든 처짐
  srf_engine::Subscription<srf_engine::msgs::JointState> joint_states_;  // 마지막에: 콜백이 위의 것을 만진다
  srf_engine::Subscription<State> arm_state_;
};

}  // namespace openarm_recycling
