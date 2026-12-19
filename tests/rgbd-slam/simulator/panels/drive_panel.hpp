#pragma once

// 시뮬레이터 창 오른쪽의 조종 단추: 누르는 동안 cmd_vel_teleop 을 20 Hz 로 내고 (→ engine 의 twist_mux → cmd_vel), 떼면 멈춤을 한 번 낸다.
// (키보드 조종은 진실 화면이 한다 — view/scene_view.cpp)
#include <QGridLayout>
#include <QPushButton>
#include <QTimer>
#include <QWidget>

#include <memory>

#include "srf_engine/node.hpp"
#include "srf_engine/qos.hpp"

class DrivePanel final : public QWidget {
 public:
  // holonomic: 옆걸음 · 오르내림 단추도 (드론)
  DrivePanel(srf_engine::Node& node, bool holonomic) {
    using srf_engine::msgs::Twist;
    auto held = std::make_shared<Twist>();
    auto* timer = new QTimer(this);
    QObject::connect(timer, &QTimer::timeout, this, [held, &node] { node.publish("cmd_vel_teleop", *held, srf_engine::QOS_COMMAND); });
    auto* grid = new QGridLayout(this);
    grid->setContentsMargins(0, 0, 0, 0);
    const auto button = [&](const char* text, int row, int column, double vx, double vy, double vz, double wz) {
      auto* b = new QPushButton(text);
      b->setFocusPolicy(Qt::NoFocus);  // 진실 화면의 키보드 조종을 뺏지 않게
      grid->addWidget(b, row, column);
      QObject::connect(b, &QPushButton::pressed, this, [=] { *held = Twist{{vx, vy, vz}, {0.0, 0.0, wz}}, timer->start(50); });
      QObject::connect(b, &QPushButton::released, this, [=, &node] { timer->stop(), node.publish("cmd_vel_teleop", Twist{}, srf_engine::QOS_COMMAND); });
    };
    button("▲ 앞으로", 0, 1, 0.15, 0, 0, 0);
    button("◀ 좌회전", 1, 0, 0, 0, 0, 0.6);
    button("▶ 우회전", 1, 2, 0, 0, 0, -0.6);
    button("▼ 뒤로", 2, 1, -0.15, 0, 0, 0);
    if (holonomic) {
      button("← 왼쪽", 0, 0, 0, 0.15, 0, 0);
      button("→ 오른쪽", 0, 2, 0, -0.15, 0, 0);
      button("⤒ 위로", 2, 0, 0, 0, 0.15, 0);
      button("⤓ 아래로", 2, 2, 0, 0, -0.15, 0);
    }
  }
};
