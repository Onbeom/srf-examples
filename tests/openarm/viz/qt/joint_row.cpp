#include "viz/qt/joint_row.hpp"

#include <QDoubleSpinBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QSignalBlocker>
#include <QSlider>
#include <QVBoxLayout>

#include <cmath>
#include <utility>

#include "viz/qt/torque_button.hpp"

namespace openarm::qt {
namespace {

constexpr double kTicks = 10.0;  // 막대 한 칸 = 0.1° · 0.1 mm

const char* color_of(srf_viz::core::Tone tone) {
  using srf_viz::core::Tone;
  return tone == Tone::Error ? "color: #ff6b6b;" : tone == Tone::Warn ? "color: #ffb36b;" : "color: #7f8ea3;";
}

}  // namespace

JointRow::JointRow(const ArmsModel::Joint& joint, Do act, QWidget* parent) : QWidget(parent), name_(joint.name), limits_(joint.limits.value_or(JointLimits{})), do_(std::move(act)) {
  auto* rows = new QVBoxLayout(this);
  rows->setContentsMargins(0, 0, 0, 2);
  rows->setSpacing(0);
  auto* line = new QHBoxLayout();
  line->setSpacing(6);
  label_ = new QLabel(this);
  load_ = new QLabel(this);
  load_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
  value_ = new QDoubleSpinBox(this);
  value_->setObjectName(QString::fromStdString(name_));
  value_->setButtonSymbols(QAbstractSpinBox::NoButtons);
  value_->setAlignment(Qt::AlignRight);
  value_->setDecimals(1);
  value_->setKeyboardTracking(false);  // Enter 를 눌러야 간다
  value_->setFocusPolicy(Qt::StrongFocus);
  value_->setFixedWidth(64);
  value_->setStyleSheet("QAbstractSpinBox { padding: 1px 4px; } QAbstractSpinBox[readOnly=\"true\"] { background: transparent; border-color: transparent; }");
  value_->setSuffix(QString::fromUtf8(limits_.linear ? " mm" : "°"));
  value_->setRange(limits_.lower * limits_.scale(), limits_.upper * limits_.scale());
  torque_ = new TorqueButton({"openarm.torque_on", "openarm.torque_off", "openarm.torque_sure", "openarm.torque_unknown"}, [this](bool on) { do_.torque(name_, on); }, this);
  torque_->setProperty("small", true);
  torque_->setFixedWidth(42);
  line->addWidget(label_);
  line->addWidget(load_, 1);
  line->addWidget(value_);
  line->addWidget(torque_);
  rows->addLayout(line);
  slider_ = new QSlider(Qt::Horizontal, this);
  slider_->setRange(static_cast<int>(std::ceil(value_->minimum() * kTicks)), static_cast<int>(std::floor(value_->maximum() * kTicks)));
  slider_->setPageStep(static_cast<int>(5 * kTicks));
  slider_->setSingleStep(static_cast<int>(kTicks));
  rows->addWidget(slider_);
  error_ = new QLabel(this);
  error_->setWordWrap(true);
  error_->setStyleSheet("color: #ff6b6b;");
  rows->addWidget(error_);
  value_->installEventFilter(this);
  slider_->installEventFilter(this);
  connect(value_, &QDoubleSpinBox::valueChanged, this, [this](double shown) { moved(shown); });
  connect(value_, &QDoubleSpinBox::editingFinished, value_, &QWidget::clearFocus);
  connect(slider_, &QSlider::valueChanged, this, [this](int ticks) { moved(ticks / kTicks); });
  show_joint(joint, false);
}

bool JointRow::eventFilter(QObject* watched, QEvent* event) {
  if (watched == value_ && event->type() == QEvent::FocusOut) {  // 적던 것을 버린다
    const QSignalBlocker quiet(value_);
    value_->setValue(at_);
    value_->findChild<QLineEdit*>()->setText(value_->textFromValue(at_) + value_->suffix());
  }
  if (event->type() != QEvent::Wheel) return QWidget::eventFilter(watched, event);
  event->ignore();
  return true;
}

void JointRow::moved(double shown) { do_.slide(name_, shown / limits_.scale()); }

void JointRow::show_joint(const ArmsModel::Joint& joint, bool movable) {
  label_->setText(QString::fromStdString(joint.label));
  load_->setText(QString::fromStdString(joint.load()));
  load_->setStyleSheet(color_of(joint.load_tone()));
  torque_->show_torque(joint.torque);
  error_->setText("E " + QString::fromStdString(joint.error));
  error_->setVisible(!joint.error.empty());
  movable = movable && joint.limits.has_value();
  slider_->setEnabled(movable);
  value_->setReadOnly(!movable);
  const QSignalBlocker quiet_value(value_), quiet_slider(slider_);
  at_ = joint.position * limits_.scale();
  if (!value_->hasFocus() || !movable || !value_->findChild<QLineEdit*>()->isModified()) value_->setValue(at_);
  if (!slider_->isSliderDown()) slider_->setValue(static_cast<int>(std::lround(joint.goal.value_or(joint.position) * limits_.scale() * kTicks)));
}

}  // namespace openarm::qt
