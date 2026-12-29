#pragma once
// 화면이 움직이는 팔 하나 (제어기 하나): 잇달아 보내는 걸음, 보여 줄 계획 하나, 가는 중인 궤적 하나. 스레드에 안전하지 않다: plan() · avoid() 만 ArmTeleop 의 자물쇠 밖에서 부른다 (몇 초 걸린다)
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "engine/arm_check.hpp"
#include "engine/arm_goals.hpp"
#include "engine/arms_config.hpp"
#include "srf_engine/action/action_client.hpp"
#include "srf_engine/context.hpp"
#include "srf_engine/msgs/control_msgs.hpp"
#include "srf_manipulation/msgs.hpp"
#include "srf_manipulation/nodes/moveit_planner_node.hpp"

namespace openarm {

class PlannedArm {
 public:
  struct Plan {
    srf_engine::msgs::control::JointTrajectory trajectory;
    bool straight = false;  // 손이 곧게 가는 길을 달라고 했다
    std::string error;      // 비지 않으면 길이 없는 까닭
  };
  struct Ended {
    std::string error;  // 비면 끝까지 갔다
  };

  // 팔마다 계획 노드가 하나씩이다: 이름을 갈라 준다 (Context::Options::remappings)
  static std::vector<srf_engine::Remapping> remappings(const std::string& controller);

  PlannedArm(srf_engine::Context& context, const std::string& name, const ArmsConfig::Controller& controller, const std::string& root_frame);

  [[nodiscard]] const std::vector<std::string>& joints() const { return goals_.joints(); }
  [[nodiscard]] bool plans() const { return planner_ != nullptr; }  // 손끝이 없는 것 (그리퍼) 은 계획하지 않는다
  [[nodiscard]] ArmGoals& goals() { return goals_; }

  [[nodiscard]] Plan plan(const srf_manipulation::PlanGoal& goal);
  // 닿는 길이면 돌아가는 길로 바꾸고, 그것도 없으면 error. now: 다른 팔까지 모든 관절. 이 팔은 goal 의 start 에 있는 것으로 본다
  void avoid(Plan& plan, const ArmCheck& check, const srf_manipulation::PlanGoal& goal, srf_manipulation::Pose now) const;

  void keep(std::int64_t id, srf_engine::msgs::control::JointTrajectory trajectory);  // 화면이 보고 있는 계획
  [[nodiscard]] std::string execute(std::int64_t id, std::int64_t token);             // 그 계획을 보낸다. 빈 글, 또는 까닭
  [[nodiscard]] bool going() const;                                                   // 궤적이 가는 중
  [[nodiscard]] std::optional<Ended> take_ended();                                    // 가던 궤적이 끝났으면 한 번만
  void watch(std::int64_t token, bool alive);                                         // 보던 화면이 죽었거나 팔을 넘겨줬으면 가던 궤적을 세운다. 취소가 안 닿았으면 다음 번에 다시

 private:
  using Planning = srf_engine::ActionClient<srf_manipulation::PlanGoal, srf_manipulation::PlanFeedback, srf_manipulation::PlanResult>;

  const srf_engine::net::AppFilter app_;  // 이 App: 계획 노드가 여기 있다
  ArmGoals goals_;
  std::unique_ptr<srf_manipulation::MoveItPlannerNode> planner_;
  std::unique_ptr<Planning> planning_;
  std::int64_t plan_ = 0;  // 0 = 없다
  srf_engine::msgs::control::JointTrajectory trajectory_;
  ArmGoals::Handle run_;  // 가는 중인 궤적
  std::int64_t run_token_ = 0;
};

}  // namespace openarm
