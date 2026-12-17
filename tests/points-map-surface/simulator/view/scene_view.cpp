#include "view/scene_view.hpp"

#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QTime>
#include <QScrollArea>
#include <QShortcut>
#include <QSplitter>
#include <QStatusBar>
#include <QStyle>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <thread>

#include "view/gpu_scene_view.hpp"

#include "srf_engine/msgs.hpp"
#include "srf_engine/node.hpp"
#include "srf_engine/qos.hpp"

namespace points_map_surface::sim {

namespace {
constexpr double kPi = 3.14159265358979323846;
}

SceneView::SceneView(SharedScene& scene, srf_simulator::SnapshotStore& snapshots, srf_engine::Node& node,
                             std::string teleop_topic, QWidget* parent)
    : QWidget(parent), scene_(scene), snapshots_(snapshots), node_(node), teleop_topic_(std::move(teleop_topic)) {
  setFocusPolicy(Qt::StrongFocus);
  setMinimumSize(480, 320);
  distance_ = scene_.view_distance;
  auto* repaint = new QTimer(this);
  connect(repaint, &QTimer::timeout, this, [this] { update(); });
  repaint->start(40);  // 25 fps 목표
  teleop_timer_ = new QTimer(this);
  connect(teleop_timer_, &QTimer::timeout, this, [this] { publish_teleop(); });
  teleop_timer_->start(50);
  fps_clock_.start();
}

QString SceneView::help_text() {
  return QStringLiteral(
      "진실 화면 (카메라와 같은 렌더러) · W/A/S/D 주행 (드론: U/O 옆걸음 · I/K 오르내림) · Q/Z 속도 · Ctrl+끌기 열기구 옮기기 (Shift: 높이) · F 따라가기 · L 라이다 · C 카메라 · "
      "드래그 회전 · 오른쪽 드래그 이동 · 휠 줌 · PageUp/PageDown (Shift+휠) 위 · 아래 · "
      "배속: << 느리게 · | 일시정지 · > 1× · >> 빠르게 (Space 일시정지, [ ] 배속)");
}

void SceneView::reset_camera() {
  yaw_ = 0.35;
  pitch_ = 0.55;
  distance_ = scene_.view_distance;
  follow_ = true;
  update();
}

render::Camera SceneView::make_camera(int width, int height) const {
  render::Camera camera;
  camera.width = width;
  camera.height = height;
  camera.set_fov(60.0 * kPi / 180.0);
  camera.near = 0.02;
  const render::Vec3 eye{target_.x - distance_ * std::cos(pitch_) * std::cos(yaw_),
                         target_.y - distance_ * std::cos(pitch_) * std::sin(yaw_),
                         target_.z + distance_ * std::sin(pitch_)};
  camera.world_from_optical = render::Pose::scale_free_look(eye, target_);
  return camera;
}

void SceneView::paintEvent(QPaintEvent* event) {
  (void)event;
  const auto snapshot = snapshots_.latest();
  if (follow_ && snapshot) {
    target_.x = snapshot->robot_pose.x;
    target_.y = snapshot->robot_pose.y;
  }
  {
    std::lock_guard<std::mutex> lock(scene_.mutex);
    instances_ = scene_.instances;
    for (auto& instance : instances_) {
      instance.material.blend = render::Blend::Opaque;
      instance.material.opacity = 1.0F;
    }
  }
  // 창보다 작게 그려 늘린다 (CPU 렌더러: 큰 창에서도 프레임을 지킨다)
  const double scale = width() > 1000 ? 0.6 : 0.8;
  const int w = std::max(64, static_cast<int>(width() * scale));
  const int h = std::max(48, static_cast<int>(height() * scale));
  const render::Camera camera = make_camera(w, h);
  render::RenderOptions options;
  options.supersample = 1;
  options.opaque = true;  // truth 뷰: 유리/텍스처 알파로 뒤가 비치지 않게
  options.threads = static_cast<int>(std::max(2U, std::thread::hardware_concurrency() / 2));
  options.vignette = 0.0F;
  QElapsedTimer timer;
  timer.start();
  render::render(camera, instances_, lighting_, frame_, options);
  render_ms_ = render_ms_ * 0.9 + timer.nsecsElapsed() / 1e6 * 0.1;

  QPainter painter(this);
  const QImage image(frame_.rgb.data(), frame_.width, frame_.height, frame_.width * 3, QImage::Format_RGB888);
  painter.setRenderHint(QPainter::SmoothPixmapTransform);
  painter.drawImage(rect(), image);

  // 라이다 (진실, 잡음 없음): 월드 점을 같은 카메라로 투영
  if (scene_.lidar && show_scan_ && snapshot && !snapshot->scan_ranges.empty()) {
    const render::Pose optical_from_world = camera.world_from_optical.inverse();
    const double sx = static_cast<double>(width()) / w, sy = static_cast<double>(height()) / h;
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(255, 60, 60, 200));
    const auto& pose = snapshot->scan_pose;
    const std::size_t beams = snapshot->scan_ranges.size();
    for (std::size_t i = 0; i < beams; ++i) {
      const float r = snapshot->scan_ranges[i];
      if (!std::isfinite(r) || r <= 0.0F) {
        continue;
      }
      const double a = pose.theta + 2 * kPi * static_cast<double>(i) / static_cast<double>(beams);
      const render::Vec3 p = optical_from_world.apply({pose.x + r * std::cos(a), pose.y + r * std::sin(a), 0.122});
      if (p.z < 0.05) {
        continue;
      }
      painter.drawEllipse(QPointF((camera.fx * p.x / p.z + camera.cx) * sx, (camera.fy * p.y / p.z + camera.cy) * sy),
                          2.0, 2.0);
    }
  }

  // HUD
  ++frames_;
  if (fps_clock_.elapsed() > 1000) {
    fps_ = frames_ * 1000.0 / static_cast<double>(fps_clock_.restart());
    frames_ = 0;
  }
  if (snapshot) {
  }
}

void SceneView::mousePressEvent(QMouseEvent* event) {
  if (editor_.press(scene_, event, make_camera(width(), height()))) {
    setFocus();
    return;
  }
  last_mouse_ = event->position().toPoint();
  orbiting_ = event->button() == Qt::LeftButton;
  panning_ = event->button() == Qt::RightButton || event->button() == Qt::MiddleButton;
  setFocus();
}

void SceneView::mouseMoveEvent(QMouseEvent* event) {
  if (editor_.move(scene_, event, make_camera(width(), height()))) return;
  const QPoint now = event->position().toPoint();
  const QPoint delta = now - last_mouse_;
  last_mouse_ = now;
  if (orbiting_) {
    yaw_ -= delta.x() * 0.008;
    pitch_ = std::clamp(pitch_ + delta.y() * 0.006, 0.05, 1.5);
  } else if (panning_) {
    follow_ = false;
    const double k = distance_ * 0.0015;
    target_.x += (-std::sin(yaw_) * delta.x() - std::cos(yaw_) * delta.y()) * k;
    target_.y += (std::cos(yaw_) * delta.x() - std::sin(yaw_) * delta.y()) * k;
  }
  update();
}

void SceneView::mouseReleaseEvent(QMouseEvent* event) {
  (void)event;
  if (editor_.release(scene_)) return;
  orbiting_ = panning_ = false;
}

void SceneView::wheelEvent(QWheelEvent* event) {
  if (event->modifiers() & Qt::ShiftModifier) {  // Shift+휠: 보는 점 위 · 아래 (Qt 는 Shift+휠을 가로 휠로 줄 때가 있다)
    const int d = event->angleDelta().y() != 0 ? event->angleDelta().y() : event->angleDelta().x();
    target_.z = std::clamp(target_.z + (d > 0 ? 0.25 : -0.25), -2.0, 15.0);
    update();
    return;
  }
  distance_ = std::clamp(distance_ * std::pow(0.999, event->angleDelta().y()), 0.3, 40.0);
  update();
}

void SceneView::keyPressEvent(QKeyEvent* event) {
  if (event->isAutoRepeat()) {
    return;
  }
  switch (event->key()) {
    case Qt::Key_F: follow_ = !follow_; break;
    case Qt::Key_PageUp: target_.z = std::min(15.0, target_.z + 0.5); break;  // 보는 점 위 · 아래 (드론 높이를 본다)
    case Qt::Key_PageDown: target_.z = std::max(-2.0, target_.z - 0.5); break;
    case Qt::Key_L: show_scan_ = !show_scan_; break;
    case Qt::Key_C:
      follow_ = false;
      target_ = {0, 0, 0};
      if (const auto snapshot = snapshots_.latest()) {
        target_ = {snapshot->robot_pose.x, snapshot->robot_pose.y, 0.0};
      }
      distance_ = 3.5;
      pitch_ = 0.9;
      break;
    case Qt::Key_Q: teleop_scale_ = std::min(4.0, teleop_scale_ * 1.25); break;
    case Qt::Key_Z: teleop_scale_ = std::max(0.1, teleop_scale_ / 1.25); break;
    default: keys_.insert(event->key());
  }
  update();
}

void SceneView::keyReleaseEvent(QKeyEvent* event) {
  if (!event->isAutoRepeat()) {
    keys_.remove(event->key());
  }
}

void SceneView::focusOutEvent(QFocusEvent* event) {
  (void)event;
  keys_.clear();  // 창을 떠나면 주행을 멈춘다
}

void SceneView::publish_teleop() {
  const auto held = [this](std::initializer_list<int> keys) {
    return std::any_of(keys.begin(), keys.end(), [this](int key) { return keys_.contains(key); });
  };
  const double forward = (held({Qt::Key_W, Qt::Key_Up}) ? 1.0 : 0.0) - (held({Qt::Key_S, Qt::Key_Down}) ? 1.0 : 0.0);
  const double left = (held({Qt::Key_A, Qt::Key_Left}) ? 1.0 : 0.0) - (held({Qt::Key_D, Qt::Key_Right}) ? 1.0 : 0.0);
  const double linear = 0.26 * teleop_scale_ * forward;
  const double angular = 1.5 * teleop_scale_ * left;
  // 드론: U/O 옆걸음 · I/K 오르내림 (누른 키는 전부 더한다 — W + D = 앞으로 가며 우회전)
  const double side = scene_.holonomic ? 0.26 * teleop_scale_ * ((held({Qt::Key_U}) ? 1.0 : 0.0) - (held({Qt::Key_O}) ? 1.0 : 0.0)) : 0.0;
  const double up = scene_.holonomic ? 0.26 * teleop_scale_ * ((held({Qt::Key_I}) ? 1.0 : 0.0) - (held({Qt::Key_K}) ? 1.0 : 0.0)) : 0.0;
  const double moving = std::abs(linear) + std::abs(angular) + std::abs(side) + std::abs(up);
  if (moving != 0.0 || last_linear_ != 0.0) {  // 멈춘 뒤 0 을 한 번 낸다
    node_.publish(teleop_topic_, srf_engine::msgs::Twist{{linear, side, up}, {0.0, 0.0, angular}}, srf_engine::QOS_COMMAND);
  }
  last_linear_ = moving;  // 직전에 움직였나
  last_angular_ = angular;
}

SimulatorWindow::SimulatorWindow(SharedScene& scene, srf_simulator::SnapshotStore& snapshots, srf_engine::Node& node,
                                 std::string teleop_topic, std::vector<QWidget*> side_panels, QWidget* camera_view,
                                 std::function<void(double)> set_speed, double initial_speed)
    : set_speed_(std::move(set_speed)), snapshots_(&snapshots), camera_view_(camera_view) {
  setWindowTitle("points-map-surface simulator (truth)");
  resize(1500, 900);

  // 배속: << 느리게 · | 일시정지 · > 1× · >> 빠르게. 월드 스텝(dt)은 그대로라 물리 품질이 유지되고,
  // 엔진 타이머는 SimulatedTimeSource 를 따르므로 주행·팔·AI 계획이 함께 빨라진다.
  auto* toolbar = addToolBar(QStringLiteral("시뮬레이션 배속"));
  toolbar->setMovable(false);
  toolbar->setFloatable(false);
  toolbar->setIconSize(QSize(18, 18));
  toolbar->setStyleSheet(QStringLiteral(R"(
    QToolBar { background: #141922; border: 0; padding: 6px 10px; spacing: 6px; }
    QToolButton { background: #242c3b; border: 1px solid #354153; border-radius: 10px; padding: 5px 10px; }
    QToolButton:hover { background: #33405a; border-color: #4b6288; }
    QToolButton:pressed { background: #465b82; }
    QToolButton#play { background: #1d6b47; border-color: #2e9a67; }
    QToolButton#play:hover { background: #278a5b; }
    QToolButton#preset { background: #1b2330; border-color: #2a3444; padding: 5px 8px;
                         font-size: 12px; color: #b8c8dc; }
    QLabel#speed { color: #e8f1ff; background: #1b2330; border: 1px solid #354153;
                   border-radius: 10px; padding: 5px 12px; font-weight: 700; }
    QLabel#gpu { color: #7cffb2; background: #102b1c; border: 1px solid #1f6f4a;
                 border-radius: 10px; padding: 5px 10px; font-weight: 700; }
    QLabel#cpu { color: #ffd479; background: #2f2511; border: 1px solid #7a5a1c;
                 border-radius: 10px; padding: 5px 10px; font-weight: 700; }
    QLabel#stats { color: #9fb0c6; background: #10161f; border: 1px solid #2a3444;
                   border-radius: 10px; padding: 5px 10px; font-family: monospace; }
  )"));
  auto add_button = [this, toolbar](QStyle::StandardPixmap icon, const QString& tip,
                                    const char* name, std::function<void()> action) {
    auto* button = new QToolButton(toolbar);
    button->setIcon(style()->standardIcon(icon));
    button->setIconSize(QSize(18, 18));
    button->setToolTip(tip);
    button->setAutoRaise(true);
    button->setObjectName(QString::fromLatin1(name));
    connect(button, &QToolButton::clicked, this, [action = std::move(action)] { action(); });
    toolbar->addWidget(button);
  };
  add_button(QStyle::SP_MediaSeekBackward, QStringLiteral("느리게 (절반)  ["), "slower",
             [this] { apply_speed((speed_ > 0.0 ? speed_ : last_speed_) * 0.5); });
  add_button(QStyle::SP_MediaPause, QStringLiteral("일시정지 / 다시 재생  [Space]"), "pause",
             [this] { toggle_pause(); });
  add_button(QStyle::SP_MediaPlay, QStringLiteral("1× 재생"), "play", [this] { apply_speed(1.0); });
  add_button(QStyle::SP_MediaSeekForward, QStringLiteral("빠르게 (두 배)  ]"), "faster",
             [this] { apply_speed((speed_ > 0.0 ? speed_ : last_speed_) * 2.0); });
  // 2의 거듭제곱 외에 자주 쓰는 배속 프리셋.
  auto add_preset = [this, toolbar](const QString& text, double speed) {
    auto* button = new QToolButton(toolbar);
    button->setText(text);
    button->setToolTip(QStringLiteral("%1배속").arg(text));
    button->setObjectName(QStringLiteral("preset"));
    button->setAutoRaise(true);
    connect(button, &QToolButton::clicked, this, [this, speed] { apply_speed(speed); });
    toolbar->addWidget(button);
  };
  add_preset(QStringLiteral("3×"), 3.0);
  add_preset(QStringLiteral("5×"), 5.0);
  add_preset(QStringLiteral("10×"), 10.0);
  add_preset(QStringLiteral("30×"), 30.0);
  add_preset(QStringLiteral("100×"), 100.0);
  auto* view_button = new QToolButton(toolbar);
  view_button->setText(QStringLiteral("CAM"));
  view_button->setToolTip(QStringLiteral("3D 진실 뷰 ↔ D435 카메라 (C)"));
  view_button->setObjectName(QStringLiteral("preset"));
  view_button->setAutoRaise(true);
  toolbar->addWidget(view_button);
  connect(view_button, &QToolButton::clicked, this, [this, view_button] {
    if (stack_ == nullptr || stack_->count() < 2) return;
    const int next = (stack_->currentIndex() + 1) % stack_->count();
    stack_->setCurrentIndex(next);
    view_button->setText(next == 0 ? QStringLiteral("CAM") : QStringLiteral("3D"));
  });
  speed_label_ = new QLabel(this);
  speed_label_->setObjectName(QStringLiteral("speed"));
  speed_label_->setContentsMargins(0, 0, 0, 0);
  speed_label_->setToolTip(QStringLiteral("시뮬레이션 배속 (Space 일시정지, [ ] 조절)"));
  toolbar->addSeparator();
  toolbar->addWidget(speed_label_);
  toolbar->addSeparator();
  auto* renderer_badge = new QLabel(gpu_renderer_available() ? QStringLiteral("GPU") : QStringLiteral("CPU"), this);
  renderer_badge->setObjectName(gpu_renderer_available() ? QStringLiteral("gpu") : QStringLiteral("cpu"));
  renderer_badge->setToolTip(gpu_renderer_available() ? QStringLiteral("OpenGL GPU 렌더러")
                                                      : QStringLiteral("CPU 소프트웨어 렌더러 (GPU 없음)"));
  toolbar->addWidget(renderer_badge);
  stats_label_ = new QLabel(QStringLiteral("—"), this);
  stats_label_->setObjectName(QStringLiteral("stats"));
  stats_label_->setToolTip(QStringLiteral("시뮬레이션 시간 / 실제 배속 (CPU·엔진이 따라가는 속도)"));
  toolbar->addWidget(stats_label_);

  auto shortcut = [this](int key, std::function<void()> action) {
    auto* sc = new QShortcut(QKeySequence(key), this);
    connect(sc, &QShortcut::activated, this, [action = std::move(action)] { action(); });
  };
  shortcut(Qt::Key_Space, [this] { toggle_pause(); });
  shortcut(Qt::Key_BracketLeft, [this] { apply_speed((speed_ > 0.0 ? speed_ : last_speed_) * 0.5); });
  shortcut(Qt::Key_BracketRight, [this] { apply_speed((speed_ > 0.0 ? speed_ : last_speed_) * 2.0); });
  shortcut(Qt::Key_C, [view_button] { view_button->click(); });

  stats_clock_.start();
  auto* stats_timer = new QTimer(this);
  connect(stats_timer, &QTimer::timeout, this, [this] { update_stats(); });
  stats_timer->start(1000);

  auto* splitter = new QSplitter(this);
  stack_ = new QStackedWidget(splitter);
  canvas_ = make_scene_view(scene, snapshots, node, std::move(teleop_topic), stack_);
  stack_->addWidget(canvas_);
  if (camera_view_ != nullptr) {
    stack_->addWidget(camera_view_);
  }
  splitter->addWidget(stack_);
  auto* container = new QWidget;
  auto* layout = new QVBoxLayout(container);
  for (auto* panel : side_panels) {
    layout->addWidget(panel);
  }
  layout->addStretch(1);
  auto* scroll = new QScrollArea;
  scroll->setWidget(container);
  scroll->setWidgetResizable(true);
  scroll->setMinimumWidth(380);
  splitter->addWidget(scroll);
  splitter->setStretchFactor(0, 1);
  setCentralWidget(splitter);
  apply_speed(initial_speed);
  statusBar()->setStyleSheet(QStringLiteral("QStatusBar { background: #141922; color: #a9b8cc; }"));
  statusBar()->showMessage(SceneView::help_text());
}

void SimulatorWindow::apply_speed(double speed) {
  constexpr double kMinSpeed = 0.125;
  constexpr double kMaxSpeed = 200.0;  // 150·200 배속도 (사용자 요청). 실제로는 계산이 따라가는 만큼만 (main.cpp 의 속도 governor 가 낮춘다)
  if (!std::isfinite(speed) || speed < 0.0) {
    speed = 0.0;
  }
  if (speed > 0.0) {
    speed = std::clamp(speed, kMinSpeed, kMaxSpeed);
    last_speed_ = speed;
  }
  speed_ = speed;
  if (set_speed_) {
    set_speed_(speed_);
  }
  if (speed_label_ != nullptr) {
    speed_label_->setText(speed_text());
  }
}

void SimulatorWindow::toggle_pause() {
  if (speed_ > 0.0) {
    apply_speed(0.0);
  } else {
    apply_speed(last_speed_);
  }
}

void SimulatorWindow::update_stats() {
  if (snapshots_ == nullptr) {
    return;
  }
  const auto snapshot = snapshots_->latest();
  if (!snapshot) {
    return;
  }
  if (!stats_clock_.isValid()) {
    stats_clock_.start();
    stats_time_ = snapshot->time;
    return;
  }
  const double wall = static_cast<double>(stats_clock_.restart()) / 1000.0;
  const double real = wall > 0.0 ? (snapshot->time - stats_time_) / wall : 0.0;
  stats_time_ = snapshot->time;
  stats_label_->setText(QStringLiteral("t %1s · real %2×")
                            .arg(snapshot->time, 0, 'f', 1)
                            .arg(real, 0, 'f', 2));
}

QString SimulatorWindow::speed_text() const {
  if (speed_ <= 0.0) {
    return QStringLiteral("일시정지");
  }
  return QStringLiteral("%1×").arg(speed_, 0, 'g', 4);
}

}  // namespace points_map_surface::sim
