#pragma once
// 화면 셋의 "팔 움직이기" (Qt · 터미널은 ArmsModel 이, 웹은 열린 화면마다 viz/web/arm_page.hpp 가 부른다): 막대는 짧은 걸음을 자꾸 보내고, 기본자세와 손잡이는 계획한 궤적을 보낸다.
//   화면 스레드에서만 부른다. 팔의 답은 뒤에서 기다리고, 끝나면 dispatcher 로 화면 스레드에 온다.
//   화면이 tick() 을 안 부르면 (멈췄거나 죽었다) 걸음도 alive 도 안 가서 팔이 선다. 그러다 돌아와도 저절로 이어 가지 않는다: 다시 켜야 한다
#include <atomic>
#include <chrono>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "srf_engine/net/app_filter.hpp"
#include "srf_viz/core/dispatcher.hpp"
#include "srf_viz/core/lifetime.hpp"
#include "srf_viz/core/signal.hpp"
#include "srf_viz/core/worker.hpp"
#include "viz/core/arm_teleop.hpp"
#include "viz/core/joint_limits.hpp"

namespace openarm {

class ArmMover {
 public:
  using Clock = std::chrono::steady_clock;
  static constexpr std::chrono::milliseconds kSilent{1000};  // 이만큼 joint_states 가 안 오면 팔이, tick() 이 안 오면 화면이 끊긴 것이다
  struct Run {
    ArmTeleop::Proposal plan;
    Clock::time_point since;
  };

  ArmMover(ArmTeleop& teleop, srf_viz::core::Dispatcher& screen);  // 둘 다 이것보다 오래 산다
  ~ArmMover();

  srf_viz::core::Signal<const std::string&> told;  // 무엇이 안 됐나 (사람의 말). 빈 글 = 이제 괜찮다
  srf_viz::core::Signal<const std::vector<srf_manipulation::Pose>&> unreachable;  // 기본자세로 가는 길이 없는 팔이 가려던 곳

  [[nodiscard]] bool driving() const { return token_ != 0; }
  [[nodiscard]] bool busy() const { return driving() || asked_ > 0; }  // 아니면 tick() 을 쉬어도 된다
  void follow(srf_engine::net::AppFilter arms);  // 화면이 다른 App (★) 을 본다: 움직이던 것을 세우고 앞 App 의 값을 잊는다
  void hear(srf_manipulation::Pose at, const std::map<std::string, JointLimits>& limits);  // 새로 온 joint_states 마다

  void start();
  void halt();
  void leave();  // 화면이 이 칸을 떠난다: 이 화면이 움직이던 것만 세우고, 켜 달라고 부탁해 둔 것은 잊는다
  void home();  // 두 팔의 모든 관절을 0 으로 (아래로 내린다). 그리퍼는 그대로: 쥔 것을 놓지 않는다. 팔 움직이기가 꺼져 있으면 켠다
  void torque(bool on, const std::string& joint = {});  // joint 가 비면 두 팔 전부. 풀면 떨어진다: 묻는 것은 화면이 한다
  void slide(const std::string& joint, double to);      // 막대. 제어기의 다른 관절은 가던 데로 가거나 서 있는다
  [[nodiscard]] std::optional<double> goal(const std::string& joint) const;  // 가고 있는 곳. 없으면 서 있다
  [[nodiscard]] srf_manipulation::Pose goals() const;                          // 가고 있는 관절 모두
  [[nodiscard]] const std::map<std::string, Run>& runs() const { return runs_; }  // 제어기 → 가는 중인 궤적
  void plan(srf_manipulation::Pose goal, const std::string& planner, std::function<void(ArmTeleop::Proposal)> then);  // 지금 자리에서 그 자리로. 아무것도 안 움직인다
  void execute(ArmTeleop::Proposal plan, std::function<void(const std::string& problem)> then);                       // 그 궤적을 보낸다. 빈 글 = 간다
  void tick();                                                                                                        // 0.1 초마다

 private:
  template <class Work, class Done>
  void ask(srf_viz::core::Worker& lane, Work work, Done done);  // done(std::optional<답>, 오류): 화면 스레드에서
  void tell(const std::string& text) { told.emit(text); }
  void take(std::int64_t token);
  void start(std::function<void()> then);
  void halt(std::function<void()> then);
  void set_torque(bool on, const std::string& joint);
  void home_next(int homing);
  void awake();
  void alive();
  void send();
  void step(const std::string& controller, const std::vector<std::string>& joints);

  ArmTeleop& teleop_;
  srf_viz::core::Dispatcher& screen_;
  srf_engine::net::AppFilter arms_;
  srf_manipulation::Pose at_;
  std::map<std::string, JointLimits> limits_;
  Clock::time_point heard_{};
  std::int64_t token_ = 0;  // 0 = 이 화면은 팔을 움직이지 않는다
  std::map<std::string, std::vector<std::string>> controllers_;
  srf_manipulation::Pose goals_;                      // 막대가 원하는 곳. 가는 중인 제어기의 모든 관절
  std::set<std::string> sending_;                     // 마지막 걸음의 답이 아직 안 온 제어기
  std::map<std::string, Clock::time_point> last_;     // 제어기 → 마지막 걸음 (막대의 자리 그대로) 을 처음 보낸 때
  std::map<std::string, Run> runs_;                   // 제어기 → 가는 중인 궤적
  bool asking_ = false;
  int asked_ = 0;                                     // 아직 답이 안 온 부탁
  Clock::time_point ticked_{};                        // 화면이 살아 있던 마지막 때
  int turn_ = 0;                                      // 멈추거나 켤 때마다: 그 앞에 부탁한 것의 늦은 답을 버린다
  int seen_ = 0;                                      // 다른 App 을 볼 때마다: 앞 App 에 시키려던 것을 버린다
  int homing_ = 0;                                    // 기본자세를 누를 때마다
  std::deque<srf_manipulation::Pose> poses_;          // 기본자세로 아직 안 보낸 팔
  std::vector<srf_manipulation::Pose> no_way_;        // 기본자세로 가는 길이 없던 팔
  std::string troubles_;
  Clock::time_point sent_{};
  std::atomic<bool> closing_{false};                  // 닫을 때 답을 기다리지 않는다
  srf_viz::core::Lifetime lifetime_;
  // 막히는 일의 줄. 멈추기는 계획이나 걸음의 답을 기다리지 않는다
  srf_viz::core::Worker control_{1}, moves_{1}, torque_{1}, slow_{1};
};

}  // namespace openarm
