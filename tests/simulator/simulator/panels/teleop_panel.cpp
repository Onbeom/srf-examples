#include "panels/teleop_panel.hpp"

#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>

#include <cmath>
#include <memory>

#include "srf_engine/node.hpp"
#include "srf_engine/qos.hpp"

namespace scenario {

namespace {
constexpr int kSteps = 1000;  // 슬라이더 눈금 (한계 사이를 1000 칸)

// 수동 주행: 버튼을 누르고 있는 동안 10 Hz 로 cmd_vel 을 낸다 (키보드 WASD 와 같은 토픽 — 실제 로봇의 텔레옵과 같은 자리). 떼면 0 을 한 번
QWidget* drive_box(srf_engine::Node& node) {
  auto* box = new QGroupBox(QStringLiteral("주행 (누르고 있는 동안)"));
  auto* grid = new QGridLayout(box);
  auto* speed = new QSlider(Qt::Horizontal);
  speed->setRange(5, 100);  // 최고 속도의 %
  speed->setValue(40);
  auto* speed_label = new QLabel(QStringLiteral("속도 40%"));
  QObject::connect(speed, &QSlider::valueChanged, speed_label, [speed_label](int v) { speed_label->setText(QStringLiteral("속도 %1%").arg(v)); });
  auto command = std::make_shared<std::pair<double, double>>(0.0, 0.0);  // 앞 (-1..1) · 왼쪽 회전 (-1..1)
  auto* timer = new QTimer(box);
  timer->setInterval(100);
  const auto send = [&node, command, speed] {
    const double k = speed->value() / 100.0;
    const double forward = command->first * k * (command->first >= 0 ? MobileManipulator::kMaxForward : MobileManipulator::kMaxBackward);
    node.publish("cmd_vel", srf_engine::msgs::Twist{{forward, 0.0, 0.0}, {0.0, 0.0, command->second * k * MobileManipulator::kMaxTurn}},
                 srf_engine::QOS_COMMAND);
  };
  QObject::connect(timer, &QTimer::timeout, box, send);
  const auto button = [&](const QString& text, double forward, double turn, int row, int col) {
    auto* b = new QPushButton(text);
    b->setAutoRepeat(false);
    QObject::connect(b, &QPushButton::pressed, box, [=] {
      *command = {forward, turn};
      send();
      timer->start();
    });
    QObject::connect(b, &QPushButton::released, box, [=] {
      timer->stop();
      *command = {0.0, 0.0};
      send();
    });
    grid->addWidget(b, row, col);
  };
  button(QStringLiteral("↖"), 1, 1, 0, 0);
  button(QStringLiteral("▲ 앞"), 1, 0, 0, 1);
  button(QStringLiteral("↗"), 1, -1, 0, 2);
  button(QStringLiteral("◀ 왼쪽"), 0, 1, 1, 0);
  button(QStringLiteral("■ 정지"), 0, 0, 1, 1);
  button(QStringLiteral("오른쪽 ▶"), 0, -1, 1, 2);
  button(QStringLiteral("▼ 뒤"), -1, 0, 2, 1);
  grid->addWidget(speed_label, 3, 0);
  grid->addWidget(speed, 3, 1, 1, 2);
  return box;
}

// 팔 하나: 관절 6 개 + 그리퍼 슬라이더 (목표값을 로봇에 준다) · 지금 값 표시 · 서 있는 자세로
QWidget* arm_box(MobileManipulator& robot, const QString& title, const std::string& prefix) {
  auto* box = new QGroupBox(title);
  auto* grid = new QGridLayout(box);
  static const char* kJoints[] = {"shoulder_pan", "shoulder_lift", "elbow", "wrist_1", "wrist_2", "wrist_3", "gripper"};
  std::vector<std::pair<QSlider*, std::string>> sliders;
  auto* timer = new QTimer(box);
  int row = 0;
  for (const char* joint : kJoints) {
    const std::string name = prefix + joint;
    const auto limit = MobileManipulator::joint_limit(name);
    const bool gripper = std::string(joint) == "gripper";
    auto* slider = new QSlider(Qt::Horizontal);
    slider->setRange(0, kSteps);
    const auto to_tick = [limit](double v) { return static_cast<int>(std::lround((v - limit.lower) / std::max(1e-9, limit.upper - limit.lower) * kSteps)); };
    const auto to_value = [limit](int t) { return limit.lower + (limit.upper - limit.lower) * t / kSteps; };
    slider->setValue(to_tick(limit.stand));
    auto* now = new QLabel;
    now->setMinimumWidth(70);
    QObject::connect(slider, &QSlider::valueChanged, box, [&robot, name, to_value](int t) { robot.set_joint_target(name, to_value(t)); });
    QObject::connect(timer, &QTimer::timeout, now, [&robot, name, now, gripper] {
      const auto joints = robot.joint_positions();
      const auto found = joints.find(name);
      if (found == joints.end()) return;
      now->setText(gripper ? QStringLiteral("%1 mm").arg(found->second * 1000.0, 0, 'f', 1)
                           : QStringLiteral("%1°").arg(found->second * 180.0 / 3.14159265358979, 0, 'f', 1));
    });
    grid->addWidget(new QLabel(QString::fromLatin1(joint)), row, 0);
    grid->addWidget(slider, row, 1);
    grid->addWidget(now, row, 2);
    sliders.emplace_back(slider, name);
    ++row;
  }
  auto* stand = new QPushButton(QStringLiteral("서 있는 자세로"));
  QObject::connect(stand, &QPushButton::clicked, box, [sliders] {
    for (const auto& [slider, name] : sliders) {
      const auto limit = MobileManipulator::joint_limit(name);
      slider->setValue(static_cast<int>(std::lround((limit.stand - limit.lower) / std::max(1e-9, limit.upper - limit.lower) * kSteps)));
    }
  });
  grid->addWidget(stand, row, 0, 1, 3);
  timer->start(200);
  return box;
}
}  // namespace

void TeleopPlugin::initialize(srf_simulator::SimWindowHost& host) {
  auto* page = new QWidget;
  auto* layout = new QVBoxLayout(page);
  layout->addWidget(drive_box(host.node()));
  layout->addWidget(arm_box(robot_, QStringLiteral("큰 팔 (UR5e · D435)"), MobileManipulator::arm_prefix(Camera::Main)));
  layout->addWidget(arm_box(robot_, QStringLiteral("왼팔 (UR3e · D405)"), MobileManipulator::arm_prefix(Camera::Left)));
  layout->addWidget(arm_box(robot_, QStringLiteral("오른팔 (UR3e · D405)"), MobileManipulator::arm_prefix(Camera::Right)));
  layout->addStretch(1);
  host.add_tab(page, QStringLiteral("Teleop"), true);
}

}  // namespace scenario
