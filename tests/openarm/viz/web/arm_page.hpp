#pragma once
// 열린 웹 화면 하나의 "팔 움직이기" (front/ArmMover.ts 의 짝). 규칙은 Qt · 터미널과 같은 ArmMover 다: 화면이 부를 때만 돈다. 화면이 멈추거나 닫히면 아무도 안 불러 팔이 선다
#include <chrono>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "srf_engine/net/app_filter.hpp"
#include "srf_engine/util/json.hpp"
#include "srf_viz/core/connection.hpp"
#include "srf_viz/core/queue_dispatcher.hpp"
#include "viz/core/arm_mover.hpp"
#include "viz/core/arm_teleop.hpp"

namespace openarm {

class ArmPage {
 public:
  explicit ArmPage(ArmTeleop& teleop);  // teleop 이 이것보다 오래 산다

  // 화면이 한 번 불렀다: 그동안 온 것을 처리하고 act 를 하고, 지금 모습을 돌려준다. to: 그 화면이 보는 App (★)
  srf_engine::Json turn(const srf_engine::net::AppFilter& to, const std::function<void(ArmPage&)>& act);
  [[nodiscard]] bool gone() const;  // 오래 안 불렀다: 닫힌 화면이다

  // act 안에서
  [[nodiscard]] ArmMover& mover() { return mover_; }
  void plan(const srf_engine::Json& params);     // {ask, goal: {관절: 값}, planner}. 답은 다음 모습의 answers 에
  void execute(const srf_engine::Json& params);  // {ask, plan}: 이 화면이 받은 계획

 private:
  srf_engine::Json state();
  void show(const ArmTeleop::Proposal& plan);  // 화면이 아직 못 받은 계획이면 다음 모습에 넣는다
  void answer(const srf_engine::Json& ask, const std::string& problem, std::int64_t plan = 0);

  srf_viz::core::QueueDispatcher screen_;
  ArmTeleop& teleop_;
  std::optional<std::string> app_;
  std::uint64_t heard_ = 0;
  std::chrono::steady_clock::time_point called_{};
  std::string note_;
  std::map<std::string, ArmTeleop::Proposal> planned_;  // 제어기 → 화면이 보고 있는 계획
  std::set<std::int64_t> shown_;                        // 화면이 받은 계획
  srf_engine::Json plans_ = srf_engine::Json::array(), answers_ = srf_engine::Json::array(), unreachable_ = srf_engine::Json::array();  // 다음 모습에 한 번만
  ArmMover mover_;
  std::vector<srf_viz::core::Connection> connections_;
};

}  // namespace openarm
