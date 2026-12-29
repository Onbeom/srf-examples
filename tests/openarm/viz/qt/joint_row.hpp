#pragma once
// OpenArm 칸의 관절 하나: 이름 · 힘 · 값 (적을 수 있다) · 토크, 그 아래 막대
#include <QWidget>

#include <functional>
#include <string>

#include "viz/core/arms_model.hpp"

class QDoubleSpinBox;
class QLabel;
class QSlider;

namespace openarm::qt {

class TorqueButton;

class JointRow final : public QWidget {
 public:
  struct Do {
    std::function<void(const std::string& joint, double to)> slide;  // rad · m
    std::function<void(const std::string& joint, bool on)> torque;
  };
  JointRow(const ArmsModel::Joint& joint, Do act, QWidget* parent = nullptr);
  void show_joint(const ArmsModel::Joint& joint, bool movable);

 protected:
  bool eventFilter(QObject* watched, QEvent* event) override;  // 바퀴로 칸을 내리거나, 적다 말고 다른 단추를 눌러 팔을 움직이지 않게

 private:
  void moved(double shown);  // 화면의 값 (° · mm)

  std::string name_;
  JointLimits limits_;
  double at_ = 0.0;  // 지금 (화면의 값)
  Do do_;
  QLabel *label_, *load_, *error_;
  QDoubleSpinBox* value_;
  TorqueButton* torque_;
  QSlider* slider_;
};

}  // namespace openarm::qt
