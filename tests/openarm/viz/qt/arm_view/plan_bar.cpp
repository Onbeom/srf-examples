#include "viz/qt/arm_view/plan_bar.hpp"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSlider>
#include <QVBoxLayout>

#include "srf_viz/qt/translator.hpp"

namespace openarm::qt {
namespace {

constexpr const char* kWay = "openarm/way";
constexpr double kSlider = 100.0;  // 막대 한 칸 = 0.01 s

void look(QWidget* widget, const QString& style) {
  if (widget->styleSheet() != style) widget->setStyleSheet(style);
}

}  // namespace

PlanBar::PlanBar(QWidget* parent) : QFrame(parent) {
  using srf_viz::qt::say;
  setObjectName("openarmPlan");
  setAttribute(Qt::WA_NoMousePropagation);  // 막대를 누른 것이 뒤의 손잡이를 잡으면 안 된다
  setCursor(Qt::ArrowCursor);
  setStyleSheet("QFrame#openarmPlan { background: rgba(15, 23, 34, 242); border: 1px solid #2b3a50; border-radius: 8px; }");
  auto* lines = new QVBoxLayout(this);
  lines->setContentsMargins(12, 10, 12, 10);
  lines->setSpacing(8);
  auto* first = new QHBoxLayout();
  first->setSpacing(10);
  side_ = new QLabel(this);
  side_->setStyleSheet("font-weight: 700;");
  text_ = new QLabel(this);
  text_->setWordWrap(true);
  way_label_ = say(new QLabel(this), "openarm.way");
  way_ = new QComboBox(this);
  way_->addItems({QString(), QString()});
  srf_viz::qt::on_language(way_, [this] {
    way_->setItemText(0, QObject::tr("openarm.way_straight"));
    way_->setItemText(1, QObject::tr("openarm.way_joint"));
  });
  way_->setCurrentIndex(QSettings("srf", "viz").value(kWay).toString() == "joint" ? 1 : 0);
  first->addWidget(side_);
  first->addWidget(text_, 1);
  first->addWidget(way_label_);
  first->addWidget(way_);
  auto* second = new QHBoxLayout();
  second->setSpacing(10);
  play_ = new QPushButton(this);
  slider_ = new QSlider(Qt::Horizontal, this);
  time_ = new QLabel(this);
  execute_ = say(new QPushButton(this), "openarm.execute");
  execute_->setObjectName("openarmExecute");
  execute_->setStyleSheet("background: #1f6f4a; border-color: #54d18c; font-weight: 600;");
  cancel_ = new QPushButton(this);
  cancel_->setObjectName("openarmCancel");
  second->addWidget(play_);
  second->addWidget(slider_, 1);
  second->addWidget(time_);
  second->addWidget(execute_);
  second->addWidget(cancel_, 0, Qt::AlignRight);
  lines->addLayout(first);
  lines->addLayout(second);
  connect(way_, &QComboBox::activated, this, [this](int index) {
    QSettings("srf", "viz").setValue(kWay, index == 1 ? "joint" : "straight");
    if (on_way) on_way();
  });
  connect(play_, &QPushButton::clicked, this, [this] { if (on_play) on_play(); });
  connect(slider_, &QSlider::valueChanged, this, [this](int value) { if (on_seek) on_seek(value / kSlider); });
  connect(execute_, &QPushButton::clicked, this, [this] { if (on_execute) on_execute(); });
  connect(cancel_, &QPushButton::clicked, this, [this] { if (on_cancel) on_cancel(); });
  hide();
}

bool PlanBar::straight() const { return way_->currentIndex() == 0; }

void PlanBar::show_plan(const std::optional<Shown>& plan) {
  setVisible(plan.has_value());
  if (!plan) return;
  const bool ready = plan->phase == Phase::Ready, going = plan->phase == Phase::Going;
  side_->setText(plan->side);
  text_->setText(plan->text);
  look(text_, plan->phase == Phase::Failed ? "color: #ff6b6b;" : "color: #54d18c;");
  way_->setVisible(!going);
  way_label_->setVisible(!going);
  play_->setVisible(ready);
  play_->setText(QObject::tr(plan->playing ? "openarm.pause" : "openarm.preview"));
  execute_->setVisible(ready);
  slider_->setVisible(ready || going);
  slider_->setEnabled(ready);
  time_->setVisible(ready || going);
  time_->setText(QString("%1 / %2 s").arg(plan->time, 0, 'f', 1).arg(plan->seconds, 0, 'f', 1));
  cancel_->setText(QObject::tr(going ? "openarm.stop" : "openarm.cancel"));
  look(cancel_, going ? "background: #7a2a2a; border-color: #9c3a3a;" : "");
  const QSignalBlocker quiet(slider_);
  slider_->setRange(0, static_cast<int>(plan->seconds * kSlider));
  if (!slider_->isSliderDown()) slider_->setValue(static_cast<int>(plan->time * kSlider));
}

}  // namespace openarm::qt
