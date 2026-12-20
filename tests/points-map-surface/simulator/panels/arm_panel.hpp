#pragma once

// 시뮬레이터 창 오른쪽의 팔 패널: 관절마다 슬라이더 (목표 각 — 팔은 1.5 rad/s 로 따라간다). recycling-ws 의 ArmPanel 자리.
#include <QLabel>
#include <QSlider>
#include <QVBoxLayout>
#include <QWidget>

#include "srf_engine/math.hpp"
#include "srf_simulator/robots/robotis/turtlebot3_manipulation/turtlebot3_manipulation.hpp"

class ArmPanel final : public QWidget {
 public:
  explicit ArmPanel(srf_simulator::robots::robotis::TurtleBot3Manipulation& robot) {
    using Arm = srf_simulator::robots::robotis::OpenManipulatorX;  // 슬라이더 범위 = 순정 관절 한계
    static const char* const names[5] = {"joint1 (돌리기)", "joint2 (어깨)", "joint3 (팔꿈치)", "joint4 (손목)", "그리퍼"};
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    const auto target = robot.arm_target();
    for (std::size_t i = 0; i < 5; ++i) {
      auto* label = new QLabel;
      auto* slider = new QSlider(Qt::Horizontal);
      slider->setRange(0, 1000);
      slider->setFocusPolicy(Qt::NoFocus);
      slider->setValue(static_cast<int>((target[i] - Arm::kLower[i]) / (Arm::kUpper[i] - Arm::kLower[i]) * 1000));
      const auto show = [=](int value) {
        const double v = Arm::kLower[i] + (Arm::kUpper[i] - Arm::kLower[i]) * value / 1000.0;
        label->setText(i < 4 ? QString("%1  %2°").arg(names[i]).arg(v * 180.0 / srf_engine::math::kPi, 0, 'f', 0) : QString("%1  %2 mm").arg(names[i]).arg(v * 1000.0, 0, 'f', 0));
        return v;
      };
      show(slider->value());
      QObject::connect(slider, &QSlider::valueChanged, this, [=, &robot](int value) {
        auto next = robot.arm_target();
        next[i] = show(value);
        robot.set_arm_target(next);
      });
      layout->addWidget(label);
      layout->addWidget(slider);
    }
  }
};
