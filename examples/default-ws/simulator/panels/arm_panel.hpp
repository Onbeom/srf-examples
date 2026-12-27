#pragma once

#include <QWidget>

#include "robots/waffle_pi_arm.hpp"
#include "srf_simulator/scene/sim_ui_plugin.hpp"

#include <array>

class QCheckBox;
class QLabel;
class QSlider;
class QTimer;

namespace srf_default_ws::sim {

// 시뮬레이터 진실 뷰 옆에 붙는 OpenMANIPULATOR 수동 조작 패널.
class ArmPanel final : public QWidget {
 public:
  explicit ArmPanel(WafflePiArm& robot, QWidget* parent = nullptr);

 private:
  void apply_sliders();
  void refresh();
  void set_target(const WafflePiArm::Joints& target);

  WafflePiArm& robot_;
  std::array<QSlider*, 5> sliders_{};
  std::array<QLabel*, 5> values_{};
  QCheckBox* manual_ = nullptr;
  QTimer* timer_ = nullptr;
  bool updating_ = false;
};

// 화면 플러그인: 시뮬레이터 창 오른쪽에 "Manipulator" 탭으로 팔 조종 (관절 슬라이더 · 수동 · HOME · STOW) 을 붙인다
class ArmPanelPlugin final : public srf_simulator::SimUiPlugin {
 public:
  explicit ArmPanelPlugin(WafflePiArm& robot) : srf_simulator::SimUiPlugin({"srf_default_ws.arm_panel", "Manipulator", "1.0", {}}), robot_(robot) {}
  void initialize(srf_simulator::SimWindowHost& host) override;

 private:
  WafflePiArm& robot_;
};

}  // namespace srf_default_ws::sim
