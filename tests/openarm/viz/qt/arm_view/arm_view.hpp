#pragma once
// OpenArm 탭 (웹의 front/ArmView.ts): 두 팔과 손끝마다 끄는 손잡이. 비치는 팔 = 관절이 갈 자리. 놓으면 그리로 가는 길을 계획한다. 주황 손가락 둘은 그리퍼를 연다
#include <QElapsedTimer>
#include <QPointF>
#include <QString>
#include <QWidget>

#include <optional>
#include <string>
#include <vector>

#include "engine/arms_config.hpp"
#include "srf_viz/qt/scene_view.hpp"
#include "srf_viz/qt/viz_model.hpp"
#include "viz/core/arm_mover.hpp"
#include "viz/qt/arm_view/arm_handle.hpp"
#include "viz/qt/arm_view/arm_ways.hpp"
#include "viz/qt/arm_view/plan_bar.hpp"
#include "viz/qt/arm_view/plan_player.hpp"

class QLabel;
class QTimer;

namespace openarm::qt {

class ArmView final : public QWidget {
 public:
  ArmView(srf_viz::qt::VizModel& viz, ArmMover& mover, const ArmsConfig& arms, QWidget* parent = nullptr);  // 모두 이것보다 오래 산다
  void refresh();  // 화면이 보이는 동안 1 초에 30 번

 protected:
  bool eventFilter(QObject* watched, QEvent* event) override;  // 장면의 마우스: 손잡이를 잡은 것만 가져간다

 private:
  struct Drag {
    ArmHandle* arm = nullptr;
    ArmHandle::Part part;
    QPointF at;
  };

  void read();  // 보는 App · 로봇의 글 · 관절값
  void let_go();
  void drop();
  void tell(const char* key);
  [[nodiscard]] std::optional<Drag> pick(QPointF at);
  void draw(QPainter& painter);

  srf_viz::qt::VizModel& viz_;
  ArmMover& mover_;
  const ArmsConfig& config_;
  srf_viz::qt::SceneView* scene_;
  PlanBar* bar_;
  QLabel* note_;
  QElapsedTimer noted_;
  std::string app_, urdf_;
  std::vector<ArmHandle> arms_;
  ArmWays ways_;
  PlanPlayer player_;
  std::optional<Drag> drag_, over_;
  QTimer* timer_;
};

}  // namespace openarm::qt
