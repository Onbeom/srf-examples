#include "viz/qt/openarm_qt_plugin.hpp"

#include <QDockWidget>
#include <QMainWindow>
#include <QTimer>

#include <optional>
#include <string>

#include "srf_viz/qt/viz_model.hpp"
#include "viz/qt/arm_view/arm_view.hpp"
#include "viz/qt/arms_panel.hpp"
#include "viz/qt/teleop/teleop_view.hpp"

namespace openarm::qt {

void OpenArmQtPlugin::initialize(srf_viz::qt::VizHost& host) {
  host_ = &host;
  model_ = std::make_unique<ArmsModel>(host.model().node().context(), arms_, check_, screen_);
  auto* dock = new QDockWidget("OpenArm", &host.window());
  dock->setObjectName("openarmDock");
  panel_ = new ArmsPanel(*model_);
  dock->setWidget(panel_);
  host.add_dock(dock, Qt::RightDockWidgetArea);
  view_ = new ArmView(host.model(), model_->mover(), arms_);
  host.add_tab(view_, "OpenArm");
  if (!phones_.empty()) {
    teleop_ = std::make_unique<PhoneTeleopModel>(host.model().node().context(), phones_, model_->phones());
    teleop_view_ = new TeleopView(host.model(), *teleop_, model_->mover(), arms_);
    host.add_tab(teleop_view_, "teleop.title");
  }
  timer_ = new QTimer(panel_);
  QObject::connect(timer_, &QTimer::timeout, panel_, [this] { refresh(); });
  timer_->start(100);
}

void OpenArmQtPlugin::refresh() {
  auto& viz = host_->model();
  screen_.drain();
  const auto app = viz.focus_robot();
  const auto to = app.empty() ? srf_engine::net::AppFilter() : srf_engine::net::app_named(app);
  model_->follow(app, to);
  if (teleop_) teleop_->follow(app, to), teleop_->tick();
  model_->hear(viz.joint_states(), viz.robot_description());
  if (const auto now = viz.diagnostics(); now != said_) said_ = now, said_at_ = std::chrono::steady_clock::now();
  std::optional<srf_engine::msgs::DiagnosticStatus> status;
  // shortcut: 다른 노드의 진단이 와도 새 소식으로 센다. 팔의 노드만 죽는 일이 생기면 그 이름의 때를 VizModel 이 말하게 한다
  if (said_ && std::chrono::steady_clock::now() - said_at_ < std::chrono::milliseconds(3500))
    for (const auto& one : said_->status)
      if (one.name == ArmsModel::kStatus) status = one;
  model_->status(std::move(status));
  model_->tick();
  panel_->refresh();
}

void OpenArmQtPlugin::shutdown() {
  if (!model_) return;
  timer_->stop();
  if (model_->mover().driving()) model_->mover().halt();
  delete panel_;  // 모두 model_ 을 쓴다
  delete view_;
  delete teleop_view_;
  panel_ = nullptr, view_ = nullptr, teleop_view_ = nullptr;
  teleop_.reset();
  model_.reset();
}

}  // namespace openarm::qt
