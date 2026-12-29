#pragma once
// 팔 하나와 그 그리퍼에게 시킨다: tests/openarm 의 궤적 제어기의 액션으로만 (한계 · 빠르기 · 충돌은 거기서 본다), 상태는 그 토픽으로
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "engine/arm_goals.hpp"
#include "engine/picking/motion.hpp"
#include "engine/picking/sent_path.hpp"
#include "srf_engine/context.hpp"
#include "srf_engine/msgs/control_msgs.hpp"
#include "srf_engine/topic/subscription.hpp"

namespace openarm_recycling {

class ArmClient {
 public:
  static constexpr double kOpen = 0.044;  // m: 손가락 하나가 다 벌린 자리

  using Sag = std::function<srf_manipulation::Joints(const srf_manipulation::Joints&)>;
  // side: left · right, lag: 길을 보내고 팔이 그 자리에 올 때까지 (s), sag: 그 자세에서 무게에 처지는 만큼 (rad). 비면 잰 것만 쓴다
  ArmClient(srf_engine::Context& context, const std::string& side, std::vector<std::string> joints, double lag = 0.0, Sag sag = {});

  [[nodiscard]] double now() const { return context_.now(); }
  [[nodiscard]] bool ready() const;                          // 두 제어기와 모든 관절의 소식이 왔다
  [[nodiscard]] std::map<std::string, double> pose() const;  // 로봇의 모든 관절 (잰 것)
  srf_manipulation::Joints begin();                          // 제어기가 지금 시키는 자리: 여기서부터 이 클라이언트가 시킨다. 처짐은 여기서 0 부터 더해 간다
  [[nodiscard]] double finger() const;                       // m: 손가락이 있는 자리 (잰 것)

  // 처짐 = 시킨 자리 − 선 자리. 길마다 자세에서 센 처짐을 미리 더 시키고, 여기서 잰 그 나머지 (쥔 물건) 를 뒤에 보내는 길이 더한다. 가는 길에서 잰다: 지금 있어야 할 자리에 견주니 늦음은 처짐이 아니다
  void measure_sag();
  [[nodiscard]] double lag() const { return lag_; }
  [[nodiscard]] double measured_lag() const;  // s: 시킨 길과 joint_states 를 견주어 잰 늦음. 진짜 팔에서도 같은 법으로 잰다
  // 팔이 begin 에 motion 의 0 초 자리에 있게: lag 만큼 앞서 시킨다. 늦게 보내면 지나간 데는 건너뛴다. 빈 글, 또는 제어기가 거절한 까닭
  std::string move(const Motion& motion, double begin);
  std::string move(const Motion& motion) { return move(motion, now() + lag_); }  // 지금 떠난다
  // 가던 길이 도중에 끊긴 까닭 (E-STOP · 스스로 선 것). 다음 길이 받아들여질 때까지 그대로다
  [[nodiscard]] const std::string& trouble();
  // trouble() 이 멈춤이 아니라 늦게 온 거절이다: 그 길은 가지 않았다
  [[nodiscard]] bool refused_late() const { return refused_late_; }
  // 까닭을 잊고 다시 계획할 자리: 거기 선다. 제어기가 지금 시키는 자리에서 처짐의 몫을 뺀 곳. 무엇 때문에 끊겼든 팔은 거기서 잇는다
  srf_manipulation::Joints resume();
  std::string grip(double opening);

 private:
  void hold(srf_manipulation::Joints at, srf_manipulation::Joints sag);  // 서 있는 길
  void follow_lag();  // mutex_ 를 쥐고: 새 joint_states 하나를 늦음에 더한다
  using State = srf_engine::msgs::control::JointTrajectoryControllerState;

  srf_engine::Context& context_;
  const std::vector<std::string> joints_;
  const std::string finger_;
  openarm::ArmGoals arm_, gripper_;
  std::string trouble_;
  bool refused_late_ = false;  // trouble_ 이 거절이다
  mutable std::mutex mutex_;
  std::map<std::string, double> pose_;
  State state_;
  const double lag_;
  const Sag weight_;
  srf_manipulation::Joints sag_;           // 잰 나머지
  SentPath path_, last_path_;              // 가는 길 · 그 앞의 길 (늦게 거절되면 팔은 아직 거기 있다)
  double lag_moved_ = 0.0, lag_off_ = 0.0;  // Σ 빠르기² · Σ 빠르기 × 벗어난 만큼: 늦음의 나머지는 둘의 비
  srf_engine::Subscription<srf_engine::msgs::JointState> joint_states_;  // 마지막에: 콜백이 위의 것을 만진다
  srf_engine::Subscription<State> arm_state_;
};

}  // namespace openarm_recycling
