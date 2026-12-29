#pragma once
// 웹 패널 (front/ArmMover.ts) 의 rpc → ArmTeleop. 안 된 까닭은 {error}, 다른 화면이 가져갔으면 {taken: true}
//   openarm/start → {token, controllers: {이름: [관절]}}
//   openarm/move {token, controller, positions, seconds} → {}
//   openarm/plan {start, goal: {관절: 값}, planner} → {plan, controller, joints, seconds, straight, times, points}
//   openarm/execute {token, controller, plan} → {}
//   openarm/alive {token} → {running: {제어기: 가는 중}, errors}
//   openarm/torque {on, joint} → {}
//   openarm/stop → {}
#include "srf_engine/util/json.hpp"
#include "srf_viz/web/web_rpc.hpp"
#include "viz/core/arm_teleop.hpp"

namespace openarm {

class ArmTeleopRpc {
 public:
  explicit ArmTeleopRpc(ArmTeleop& teleop) : teleop_(teleop) {}  // teleop 이 이것보다 오래 산다
  void add_to(srf_viz::web::WebRpc& rpc);                        // 이것이 rpc 보다 오래 산다

 private:
  srf_engine::Json start();
  srf_engine::Json move(const srf_engine::Json& params);
  srf_engine::Json plan(const srf_engine::Json& params);
  srf_engine::Json execute(const srf_engine::Json& params);
  srf_engine::Json alive(const srf_engine::Json& params);
  srf_engine::Json torque(const srf_engine::Json& params);

  ArmTeleop& teleop_;
};

}  // namespace openarm
