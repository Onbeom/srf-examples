#pragma once
// 화면 → 팔 (robot · simulator) 의 액션 <제어기>/follow_joint_trajectory. 막는 것은 팔 쪽이 한다 (engine/robot). 화면 셋이 모두 ArmMover 로 부른다
//   명령은 부른 스레드의 대상 (★) 에게 간다. 멈추기만 모든 App 에. 답을 기다린다: 화면 스레드에서 부르지 않는다. 어느 스레드에서 불러도 된다
#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "engine/arm_check.hpp"
#include "engine/arms_config.hpp"
#include "srf_engine/context.hpp"
#include "srf_engine/lifecycle/lifecycle_service_client.hpp"
#include "srf_engine/node.hpp"
#include "viz/core/arm_states.hpp"
#include "viz/core/planned_arm.hpp"

namespace openarm {

class ArmTeleop {
 public:
  struct Drive {
    std::int64_t token = 0;                                       // 움직이는 화면은 하나다: 새로 켠 화면이 가져간다
    std::map<std::string, std::vector<std::string>> controllers;  // 이름 → 관절. 비면 팔이 명령을 안 받는다 (안 붙었거나 --read-only)
  };
  struct Answer {
    bool taken = false;  // 다른 화면이 가져갔거나 멈췄다
    std::string error;   // 앞의 것이나 이것이 안 된 까닭 (거절 · E-STOP · 다른 App 이 팔을 가져갔다). 그러면 화면도 그만 간다: E-STOP 을 푼 팔이 저절로 움직이면 안 된다
  };
  struct Proposal {
    std::int64_t id = 0;
    std::string controller, error;
    bool straight = false;
    srf_engine::msgs::control::JointTrajectory trajectory;
  };
  struct Progress {
    bool taken = false;
    std::map<std::string, bool> running;        // 가는 중 · 막 끝난 제어기
    std::map<std::string, std::string> errors;  // 끝까지 못 간 까닭
  };

  static std::vector<srf_engine::Remapping> remappings(const ArmsConfig& arms);  // Context::Options::remappings 에 넣는다

  // check: 없으면 (화면 쪽에 로봇의 파일이 없으면) 충돌은 팔이 있는 쪽만 본다
  ArmTeleop(srf_engine::Context& context, const ArmsConfig& arms, const ArmCheck* check, srf_engine::LifecycleServiceClient* phones = nullptr);
  ~ArmTeleop();

  [[nodiscard]] const ArmStates& states() const { return states_; }

  Drive start();
  Answer move(std::int64_t token, const std::string& controller, std::vector<double> positions, double seconds);
  // 팔마다 하나 있는 srf-manipulation 의 계획 노드가 세우고, 다른 팔이나 제 몸에 닿는 길이면 거절한다. 아무것도 안 움직인다. start · goal: 관절 → 값
  Proposal plan(const srf_manipulation::Pose& start, const srf_manipulation::Pose& goal, const std::string& planner);
  Answer execute(std::int64_t token, const std::string& controller, std::int64_t plan);  // 보여 준 그 궤적을 보낸다
  Progress alive(std::int64_t token);  // 궤적이 가는 동안 화면이 자꾸 부른다. kSilent 동안 안 오면 그 궤적을 취소한다 (화면이 죽었다)
  std::string torque(bool on, const std::string& joint = {});  // joint 가 비면 두 팔 전부 (노드 openarm 의 activate · deactivate), 있으면 그 관절만 (<관절>/set_torque). 풀면 떨어진다. 빈 글, 또는 까닭
  std::string stop();  // 두 팔을 세우고 아무 화면도 더 못 움직이게 한다. 빈 글, 또는 까닭

 private:
  using Clock = std::chrono::steady_clock;

  void watch();

  srf_engine::Context& context_;
  srf_engine::Node node_;
  ArmStates states_;
  const ArmCheck* const check_;
  srf_engine::LifecycleServiceClient arms_torque_;
  srf_engine::LifecycleServiceClient* phones_;  // 폰으로 움직이는 노드. 탭의 것과 같은 하나라야 켜지는 중에 멈춰도 멈춘다. 없으면 nullptr
  std::mutex mutex_;                            // 아래 전부
  Clock::time_point alive_{};
  std::int64_t plans_ = 0;
  std::map<std::string, std::unique_ptr<PlannedArm>> arms_;  // 제어기 이름 → 팔. 만든 뒤로 늘지도 줄지도 않는다
  // 때에서 시작한다: 게이트웨이를 다시 켜도 전에 열어 둔 화면의 것과 겹치지 않는다
  std::int64_t token_ = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
};

}  // namespace openarm
