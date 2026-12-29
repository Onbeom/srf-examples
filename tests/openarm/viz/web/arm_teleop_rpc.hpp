#pragma once
// 웹 패널 (front/ArmMover.ts) 의 rpc: openarm/<할 일> {page, …} → 그 화면의 지금 모습. 화면마다 ArmPage 하나
//   할 일: start · stop · home · torque {on, joint} · slide {goals: {관절: 값}} · plan {ask, goal, planner} · execute {ask, plan} · tick (움직이거나 답을 기다리는 동안 자꾸)
//   모습: {driving, busy (계속 tick 할 것), note, goals: {관절: 가는 곳}, runs: {제어기: {plan, gone (s)}}, plans: [처음 보이는 궤적], answers: [{ask, error, plan}], unreachable: [{관절: 값}]}
#include <functional>
#include <map>
#include <memory>
#include <string>

#include "srf_engine/util/json.hpp"
#include "srf_viz/core/worker.hpp"
#include "srf_viz/web/web_rpc.hpp"
#include "viz/core/arm_teleop.hpp"
#include "viz/web/arm_page.hpp"

namespace openarm {

class ArmTeleopRpc {
 public:
  explicit ArmTeleopRpc(ArmTeleop& teleop) : teleop_(teleop) {}  // teleop 이 이것보다 오래 산다
  void add_to(srf_viz::web::WebRpc& rpc);                        // 이것이 rpc 보다 오래 산다

 private:
  srf_engine::Json turn(const srf_engine::Json& params, const std::function<void(ArmPage&)>& act);
  void close_gone();

  ArmTeleop& teleop_;
  std::map<std::string, std::shared_ptr<ArmPage>> pages_;  // 화면의 이름 →. rpc 의 한 스레드에서만
  srf_viz::core::Worker closing_{1};                       // 닫힌 화면은 도는 계획을 기다렸다 사라진다: 다른 화면의 멈추기가 그것을 기다리면 안 된다
};

}  // namespace openarm
