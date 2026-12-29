#include "viz/qt/torque_button.hpp"

#include <utility>

namespace openarm::qt {

TorqueButton::TorqueButton(Words words, std::function<void(bool)> turn, QWidget* parent) : QPushButton(parent), words_(words), turn_(std::move(turn)) {
  connect(this, &QPushButton::clicked, this, [this] { press(); });
  show_torque(std::nullopt);
}

void TorqueButton::show_torque(std::optional<bool> on) {
  if (!on || !*on) asked_ = {};
  on_ = on;
  setEnabled(on.has_value());
  setText(QObject::tr(!on ? words_.unknown : !*on ? words_.off : asking() ? words_.sure : words_.on));
  const QString look = !on ? "" : !*on ? "color: #e0a030;" : asking() ? "background: #a02a2e; color: #ffffff; font-weight: 600;" : "background: #1f6b43; color: #ffffff;";
  if (styleSheet() != look) setStyleSheet(look);
}

void TorqueButton::press() {
  if (!on_) return;
  if (!*on_) return turn_(true);
  if (!asking()) {
    asked_ = Clock::now();
  } else if (Clock::now() - asked_ > std::chrono::milliseconds(400)) {
    asked_ = {};
    turn_(false);
  }
  show_torque(on_);
}

}  // namespace openarm::qt
