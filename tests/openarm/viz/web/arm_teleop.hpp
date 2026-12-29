#pragma once
// 패널의 슬라이더 → 팔 (robot · simulator) 의 액션 <제어기>/follow_joint_trajectory (front/Arms.ts). 막는 것은 팔 쪽이 한다 (engine/robot)
//   openarm/start → {token, controllers: {이름: [관절]}}: 움직이는 화면은 하나다. 새로 켠 화면이 가져가고, controllers 가 비면 팔이 명령을 안 받는다 (안 붙었거나 --read-only)
//   openarm/move {token, controller, positions, seconds} → {} · {taken: true} · {error}: error 는 앞의 걸음이 안 된 까닭 (거절 · E-STOP · 다른 App 이 팔을 가져갔다). 그러면 이 걸음은 안 보내고 화면도 그만 간다: E-STOP 을 푼 팔이 저절로 움직이면 안 된다
//   openarm/plan {start, goal: {관절: 값}, planner} → {plan, controller, joints, seconds, straight, times, points} · {error}: 팔마다 하나 있는 srf-manipulation 의 계획 노드가 세우고, 다른 팔이나 제 몸에 닿는 길이면 거절한다. 아무것도 안 움직인다
//   openarm/execute {token, controller, plan} → {} · {taken} · {error}: 보여 준 그 궤적을 보낸다
//   openarm/alive {token} → {running: {제어기: 가는 중}, errors} · {taken}: 궤적이 가는 동안 화면이 자꾸 부른다. kSilent 동안 안 오면 그 궤적을 취소한다 (화면이 죽었다)
//   openarm/torque {on, joint} → {} · {error}: joint 가 비면 두 팔 전부 (노드 openarm 의 activate · deactivate), 있으면 그 관절만 (<관절>/set_torque). 풀면 떨어진다. 화면이 고른 App (★) 의 팔에게만
//   openarm/stop: 두 팔을 세우고 아무 화면도 더 못 움직이게 한다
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
#include "srf_engine/util/json.hpp"
#include "srf_viz/web/web_rpc.hpp"
#include "viz/web/planned_arm.hpp"

namespace openarm {

class ArmTeleop {
 public:
  static std::vector<srf_engine::Remapping> remappings(const ArmsConfig& arms);  // Context::Options::remappings 에 넣는다

  // check: 없으면 (화면 쪽에 로봇의 파일이 없으면) 충돌은 팔이 있는 쪽만 본다
  ArmTeleop(srf_engine::Context& context, const ArmsConfig& arms, const ArmCheck* check, srf_engine::LifecycleServiceClient* phones = nullptr);
  ~ArmTeleop();

  void add_rpc(srf_viz::web::WebRpc& rpc);

 private:
  using Clock = std::chrono::steady_clock;

  srf_engine::Json start();
  srf_engine::Json move(const srf_engine::Json& params);
  srf_engine::Json plan(const srf_engine::Json& params);
  srf_engine::Json execute(const srf_engine::Json& params);
  srf_engine::Json alive(const srf_engine::Json& params);
  srf_engine::Json torque(const srf_engine::Json& params);
  srf_engine::Json stop();
  void watch();

  srf_engine::Context& context_;
  srf_engine::Node node_;
  const ArmCheck* const check_;
  srf_engine::LifecycleServiceClient arms_torque_;
  srf_engine::LifecycleServiceClient* phones_;  // 폰으로 움직이는 노드. 탭의 것과 같은 하나라야 켜지는 중에 멈춰도 멈춘다. 없으면 nullptr
  std::mutex mutex_;                            // 아래 전부
  srf_manipulation::Pose now_;                  // 관절 → 마지막 joint_states
  Clock::time_point alive_{};
  std::int64_t plans_ = 0;
  std::map<std::string, std::unique_ptr<PlannedArm>> arms_;  // 제어기 이름 → 팔. 만든 뒤로 늘지도 줄지도 않는다
  // 때에서 시작한다: 게이트웨이를 다시 켜도 전에 열어 둔 화면의 것과 겹치지 않는다
  std::int64_t token_ = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
};

}  // namespace openarm
