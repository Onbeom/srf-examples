#pragma once
// 두 팔이 있는 3D 장면: 보는 로봇의 팔들과 지금 관절값, 이 화면이 보낸 길. 탭 OpenArm (ArmView) 과 폰으로 팔 움직이기 (teleop/TeleopArms) 가 같이 쓴다
#include <string>
#include <vector>

#include "engine/arms_config.hpp"
#include "srf_viz/qt/scene_view.hpp"
#include "srf_viz/qt/viz_model.hpp"
#include "viz/core/arm_mover.hpp"
#include "viz/qt/arm_view/arm_handle.hpp"
#include "viz/qt/arm_view/arm_ways.hpp"

namespace openarm::qt {

class ArmScene {
 public:
  ArmScene(srf_viz::qt::VizModel& viz, ArmMover& mover, const ArmsConfig& arms, QWidget* parent);  // 모두 이것보다 오래 산다

  bool read();  // 보는 App · 로봇의 글 · 관절값. true = 다른 로봇이다: arms() 를 새로 만들었다
  [[nodiscard]] srf_viz::qt::SceneView* view() const { return view_; }
  [[nodiscard]] std::vector<ArmHandle>& arms() { return arms_; }
  [[nodiscard]] ArmWays& ways() { return ways_; }
  [[nodiscard]] const srf_manipulation::Pose& now() const { return now_; }
  [[nodiscard]] const std::string& root() const { return config_.root_frame(); }

 private:
  srf_viz::qt::VizModel& viz_;
  ArmMover& mover_;
  const ArmsConfig& config_;
  srf_viz::qt::SceneView* view_;
  std::string app_, urdf_;
  std::vector<ArmHandle> arms_;
  srf_manipulation::Pose now_;
  ArmWays ways_;
};

}  // namespace openarm::qt
