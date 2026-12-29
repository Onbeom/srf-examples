#include "viz/qt/arms_panel.hpp"

#include <QGridLayout>
#include <QHideEvent>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include "srf_viz/core/i18n.hpp"
#include "srf_viz/qt/translator.hpp"
#include "viz/qt/joint_row.hpp"
#include "viz/qt/torque_button.hpp"

namespace openarm::qt {
namespace {

const char* color_of(srf_viz::core::Tone tone) {
  using srf_viz::core::Tone;
  return tone == Tone::Good ? "color: #46c37b;" : tone == Tone::Warn ? "color: #e0a030;" : "color: #ff7070;";
}

void show_said(QLabel* label, const ArmsModel::Said& said) {
  label->setText(QString::fromStdString(said.text));
  label->setStyleSheet(color_of(said.tone));
  label->setVisible(!said.text.empty());
}

}  // namespace

ArmsPanel::ArmsPanel(ArmsModel& model, QWidget* parent) : QWidget(parent), model_(model) {
  using srf_viz::qt::say;
  auto* outer = new QVBoxLayout(this);
  outer->setContentsMargins(10, 8, 10, 8);
  outer->setSpacing(6);
  link_ = new QLabel(this);
  trouble_ = new QLabel(this);
  note_ = new QLabel(this);
  for (auto* label : {link_, trouble_, note_}) label->setWordWrap(true);
  move_ = say(new QPushButton(this), "openarm.move");
  move_->setObjectName("openarmMove");
  move_->setCheckable(true);
  auto* stop = say(new QPushButton(this), "openarm.stop");
  stop->setObjectName("openarmStop");
  stop->setStyleSheet("background: #7a2529; color: #ffffff; font-weight: 600;");
  auto* home = say(new QPushButton(this), "openarm.home");
  home->setObjectName("openarmHome");
  auto& mover = model_.mover();
  torque_ = new TorqueButton({"openarm.torque_all_on", "openarm.torque_all_off", "openarm.torque_all_sure", "openarm.torque_all_unknown"}, [&mover](bool on) { mover.torque(on); }, this);
  auto* buttons = new QGridLayout();
  buttons->addWidget(move_, 0, 0);
  buttons->addWidget(stop, 0, 1);
  buttons->addWidget(home, 1, 0);
  buttons->addWidget(torque_, 1, 1);
  connect(move_, &QPushButton::clicked, this, [&mover] { mover.driving() ? mover.halt() : mover.start(); });
  connect(stop, &QPushButton::clicked, this, [&mover] { mover.halt(); });
  connect(home, &QPushButton::clicked, this, [&mover] { mover.home(); });

  auto* scroll = new QScrollArea(this);
  scroll->setWidgetResizable(true);
  scroll->setFrameShape(QFrame::NoFrame);
  scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* inside = new QWidget(scroll);
  column_ = new QVBoxLayout(inside);
  column_->setContentsMargins(0, 0, 6, 0);
  column_->addStretch(1);
  scroll->setWidget(inside);

  outer->addWidget(link_);
  outer->addLayout(buttons);
  outer->addWidget(trouble_);
  outer->addWidget(note_);
  outer->addWidget(scroll, 1);
  srf_viz::qt::on_language(this, [this] { made_of_.clear(); });  // 팔의 이름을 다시 적는다
  refresh();
}

void ArmsPanel::hideEvent(QHideEvent* event) {
  model_.mover().leave();
  QWidget::hideEvent(event);
}

void ArmsPanel::make_rows() {
  delete list_;
  rows_.clear();
  list_ = new QWidget(this);
  auto* lines = new QVBoxLayout(list_);
  lines->setContentsMargins(0, 0, 0, 0);
  lines->setSpacing(2);
  auto& mover = model_.mover();
  std::string side;
  for (const auto& joint : model_.joints()) {
    if (joint.side != side) {
      side = joint.side;
      auto* title = new QLabel(QObject::tr(("openarm." + side).c_str()), list_);
      title->setStyleSheet("font-weight: 700; padding-top: 6px;");
      lines->addWidget(title);
    }
    rows_.push_back(new JointRow(joint, {.slide = [&mover](const std::string& name, double to) { mover.slide(name, to); }, .torque = [&mover](const std::string& name, bool on) { mover.torque(on, name); }}, list_));
    lines->addWidget(rows_.back());
  }
  column_->insertWidget(0, list_);
}

void ArmsPanel::refresh() {
  show_said(link_, model_.link());
  show_said(trouble_, model_.trouble());
  show_said(note_, {model_.note(), srf_viz::core::Tone::Error});
  const bool driving = model_.mover().driving();
  move_->setChecked(driving);
  move_->setStyleSheet(driving ? "background: #1f6b43; color: #ffffff; font-weight: 600;" : "");
  torque_->show_torque(model_.torque());

  const auto& joints = model_.joints();
  std::vector<std::string> names;
  for (const auto& joint : joints) names.push_back(joint.name + (joint.limits ? "+" + std::to_string(joint.limits->lower) + "," + std::to_string(joint.limits->upper) : ""));
  if (names != made_of_ || rows_.size() != joints.size()) make_rows(), made_of_ = std::move(names);
  for (std::size_t i = 0; i < rows_.size(); ++i) rows_[i]->show_joint(joints[i], driving);
  if (list_ != nullptr) list_->setEnabled(!model_.silent());
}

}  // namespace openarm::qt
