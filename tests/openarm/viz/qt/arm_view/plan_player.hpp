#pragma once
// 손잡이를 놓은 자리까지의 궤적 (웹의 front/PlanPlayer.ts): 계획하고, 화면에서 틀어 보고, 막대의 단추가 팔을 보낸다
#include <chrono>
#include <functional>
#include <optional>
#include <vector>

#include "viz/core/arm_mover.hpp"
#include "viz/qt/arm_view/arm_handle.hpp"
#include "viz/qt/arm_view/plan_bar.hpp"

namespace openarm::qt {

class PlanPlayer {
 public:
  // let_go: 사람이 계획을 버렸다. 손잡이가 팔로 돌아간다. mover · bar 는 이것보다 오래 산다
  PlanPlayer(ArmMover& mover, PlanBar& bar, std::function<void()> let_go);

  void ask(ArmHandle& arm);  // 손잡이가 있는 자리로 가는 길을 계획하고, 오면 한 번 튼다. arm 은 forget() 까지 산다
  void forget() { if (planned_ && planned_->phase != PlanBar::Phase::Going) planned_.reset(); }  // 가는 중인 것은 남는다: 막대의 멈추기가 사라지면 안 된다
  void clear() { planned_.reset(); }  // 팔들이 바뀐다
  void step();  // 시간이 가고 막대가 그것을 보인다
  [[nodiscard]] std::optional<srf_manipulation::Joints> playing(const ArmHandle& arm) const;  // 틀고 있는 계획의 지금 자세
  [[nodiscard]] std::vector<srf_engine::msgs::Vector3> way() const;                           // 계획한 손의 길. 가는 중이면 비었다

 private:
  using Clock = std::chrono::steady_clock;
  struct Planned {
    int turn = 0;  // 늦게 온 앞 계획의 답을 버린다
    ArmHandle* arm = nullptr;
    PlanBar::Phase phase = PlanBar::Phase::Planning;
    QString text;
    ArmTeleop::Proposal plan;
    std::vector<srf_engine::msgs::Vector3> way;
    double time = 0.0;
    bool playing = true;
    bool sent = false;  // 팔에 보냈고 답은 아직이다
  };

  [[nodiscard]] bool mine(int turn) const { return planned_ && planned_->turn == turn; }
  void take(ArmTeleop::Proposal plan, bool straight);
  void play();
  void execute();

  ArmMover& mover_;
  PlanBar& bar_;
  std::function<void()> let_go_;
  std::optional<Planned> planned_;
  int turns_ = 0;
  Clock::time_point stepped_ = Clock::now();
};

}  // namespace openarm::qt
