#pragma once
// Qt 화면의 OpenArm 칸 (ArmsPanel), 탭 OpenArm (ArmView) 과 폰으로 팔 움직이기 (teleop/TeleopView). App 은 executor_threads > 0 이고 ArmTeleop::remappings 를 가져야 한다
#include <chrono>
#include <memory>
#include <utility>

#include "srf_viz/core/queue_dispatcher.hpp"
#include "srf_viz/qt/viz_plugin.hpp"
#include "viz/core/arms_model.hpp"
#include "viz/core/phone_teleop_model.hpp"

class QTimer;

namespace openarm::qt {

class ArmView;
class ArmsPanel;
class TeleopView;

class OpenArmQtPlugin final : public srf_viz::qt::VizPlugin {
 public:
  // arms · check 는 이것보다 오래 산다. phones 가 비면 폰의 탭이 없다
  OpenArmQtPlugin(const ArmsConfig& arms, const ArmCheck* check, PhoneTeleopModel::Phones phones) : VizPlugin({"openarm", "OpenArm", "1.0", {"joint_states", "robot_description", "diagnostics"}}), arms_(arms), check_(check), phones_(std::move(phones)) {}
  void initialize(srf_viz::qt::VizHost& host) override;
  void shutdown() override;

 private:
  void refresh();

  const ArmsConfig& arms_;
  const ArmCheck* check_;
  const PhoneTeleopModel::Phones phones_;
  srf_viz::qt::VizHost* host_ = nullptr;
  srf_viz::core::QueueDispatcher screen_;
  std::unique_ptr<ArmsModel> model_;
  std::unique_ptr<PhoneTeleopModel> teleop_;
  ArmsPanel* panel_ = nullptr;
  ArmView* view_ = nullptr;
  TeleopView* teleop_view_ = nullptr;
  QTimer* timer_ = nullptr;
  std::shared_ptr<const srf_engine::msgs::DiagnosticArray> said_;
  std::chrono::steady_clock::time_point said_at_{};
};

}  // namespace openarm::qt
