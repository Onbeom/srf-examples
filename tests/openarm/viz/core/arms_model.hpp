#pragma once
// Qt · 터미널의 OpenArm 화면이 보여 주는 것과 시키는 것 (웹의 front/Arms.ts): 관절마다 한 줄, 팔이 소식을 보내나, 무엇이 잘못됐나, 토크.
//   화면은 받은 것을 넣어 주고 (hear · status) 0.1 초마다 tick() 을 부른다. 화면 스레드에서만
#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "srf_engine/lifecycle/lifecycle_service_client.hpp"
#include "srf_engine/msgs.hpp"
#include "srf_viz/core/connection.hpp"
#include "srf_viz/core/dispatcher.hpp"
#include "srf_viz/core/tone.hpp"
#include "viz/core/arm_mover.hpp"
#include "viz/core/arm_teleop.hpp"
#include "viz/core/joint_limits.hpp"

namespace openarm {

class ArmsModel {
 public:
  static constexpr const char* kStatus = "OpenArm";  // diagnostics 에서 팔의 이름 (노드 openarm 의 diagnostics_name)

  struct Joint {
    std::string name, side, label;  // side: left · right. label: 이 화면에서 부르는 이름
    std::optional<JointLimits> limits;
    double position = 0.0;
    std::optional<double> effort;
    std::optional<double> goal;  // 가고 있는 곳
    std::optional<bool> torque;  // 없으면 아무도 말해 주지 않는다
    std::string error;           // 빈 글 = 괜찮다

    [[nodiscard]] std::string value() const;   // "48.3°" · "12.0 mm"
    [[nodiscard]] std::string load() const;    // "3.38 N·m"
    [[nodiscard]] srf_viz::core::Tone load_tone() const;  // 모터가 낼 수 있는 힘에 가까우면 노랑 · 빨강
  };
  struct Said {
    std::string text;
    srf_viz::core::Tone tone = srf_viz::core::Tone::Normal;
  };

  ArmsModel(srf_engine::Context& context, const ArmsConfig& arms, const ArmCheck* check, srf_viz::core::Dispatcher& screen);

  void follow(const std::string& app, const srf_engine::net::AppFilter& to);  // 보는 App (★). 바뀌었으면 앞 App 의 값을 잊는다
  void hear(const std::shared_ptr<const srf_engine::msgs::JointState>& state, const std::shared_ptr<const srf_engine::msgs::String>& urdf);  // 가장 최근 것. 같은 것을 또 주면 새 소식이 아니다
  void status(std::optional<srf_engine::msgs::DiagnosticStatus> status);  // 없으면 지금은 아무 말이 없다
  void tick();

  [[nodiscard]] ArmMover& mover() { return mover_; }
  [[nodiscard]] srf_engine::LifecycleServiceClient& phones() { return phones_; }  // 폰으로 움직이는 노드
  [[nodiscard]] const std::vector<Joint>& joints() const { return joints_; }  // 왼팔, 오른팔. 팔마다 그리퍼가 마지막
  [[nodiscard]] Said link() const;     // 팔이 관절 값을 보내나
  [[nodiscard]] bool silent() const;   // 보내다가 끊겼거나 아직 안 왔다
  [[nodiscard]] Said trouble() const;  // 팔이 스스로 말하는 까닭. 빈 글 = 괜찮다
  [[nodiscard]] const std::string& note() const { return note_; }  // 시킨 것이 안 된 까닭
  void tell(std::string note) { note_ = std::move(note); }
  [[nodiscard]] std::optional<bool> torque() const;                // 두 팔 전부

 private:
  void read();  // joints_ 를 지금 값으로
  [[nodiscard]] std::string said(const std::string& key) const;

  std::vector<Joint> known_;  // 설정에 있는 관절. 두 번째 손가락은 첫째를 따라가므로 없다
  std::vector<Joint> joints_;
  srf_engine::LifecycleServiceClient phones_;  // 멈추기는 폰으로 움직이는 것도 끈다
  ArmTeleop teleop_;
  std::optional<std::string> app_;
  std::shared_ptr<const srf_engine::msgs::JointState> state_;
  std::shared_ptr<const srf_engine::msgs::String> urdf_;
  std::map<std::string, JointLimits> limits_;
  std::chrono::steady_clock::time_point heard_{};
  std::optional<srf_engine::msgs::DiagnosticStatus> status_;
  std::string note_;
  ArmMover mover_;  // teleop_ 보다 먼저 사라진다
  srf_viz::core::Connection told_;
};

}  // namespace openarm
