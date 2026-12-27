#pragma once
// 이동 매니퓰레이터 조종 탭 (화면 플러그인): 수동 주행 (누르고 있는 동안 cmd_vel) + 팔 셋 (큰 팔 · 왼팔 · 오른팔) 의 관절 6 개 · 그리퍼 슬라이더
#include "robots/mobile_manipulator/mobile_manipulator.hpp"
#include "srf_simulator/scene/sim_ui_plugin.hpp"

namespace scenario {

class TeleopPlugin final : public srf_simulator::SimUiPlugin {
 public:
  explicit TeleopPlugin(MobileManipulator& robot) : srf_simulator::SimUiPlugin({"scenario.teleop", "Teleop", "1.0", {}}), robot_(robot) {}
  void initialize(srf_simulator::SimWindowHost& host) override;

 private:
  MobileManipulator& robot_;
};

}  // namespace scenario
