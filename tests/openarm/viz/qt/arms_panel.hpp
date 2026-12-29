#pragma once
// Qt 화면 오른쪽의 OpenArm 칸 (웹의 front/Arms.ts): 팔 움직이기 · 멈추기 · 기본자세 · 전체 토크, 관절마다 JointRow. 칸을 닫거나 다른 탭으로 가면 팔이 선다
#include <QWidget>

#include <string>
#include <vector>

#include "viz/core/arms_model.hpp"

class QLabel;
class QPushButton;
class QVBoxLayout;

namespace openarm::qt {

class JointRow;
class TorqueButton;

class ArmsPanel final : public QWidget {
 public:
  explicit ArmsPanel(ArmsModel& model, QWidget* parent = nullptr);  // model 이 이것보다 오래 산다
  void refresh();                                                   // model.tick() 뒤마다

 protected:
  void hideEvent(QHideEvent* event) override;

 private:
  void make_rows();

  ArmsModel& model_;
  QLabel *link_, *trouble_, *note_;
  QPushButton* move_;
  TorqueButton* torque_;
  QWidget* list_ = nullptr;
  QVBoxLayout* column_;
  std::vector<std::string> made_of_;  // 줄을 만든 관절과 그 한계
  std::vector<JointRow*> rows_;
};

}  // namespace openarm::qt
