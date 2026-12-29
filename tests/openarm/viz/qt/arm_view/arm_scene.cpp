#include "viz/qt/arm_view/arm_scene.hpp"

namespace openarm::qt {

ArmScene::ArmScene(srf_viz::qt::VizModel& viz, ArmMover& mover, const ArmsConfig& arms, QWidget* parent)
    : viz_(viz), mover_(mover), config_(arms), view_(new srf_viz::qt::SceneView(viz, parent)), ways_(mover, viz.robot_model()) {
  for (const char* layer : {"axes", "scan", "imu", "map", "global_costmap", "local_costmap", "plan", "local_plan", "trail", "odom", "filtered"}) view_->set_enabled(layer, false);
}

bool ArmScene::read() {
  const auto description = viz_.robot_description();
  const auto app = viz_.focus_robot();
  const std::string text = description ? description->data : std::string();
  const bool other = app != app_ || text != urdf_;
  if (other) {
    app_ = app, urdf_ = text;
    now_.clear();
    arms_ = ArmHandle::of(urdf_, config_, mover_);
  }
  if (const auto state = viz_.joint_states()) {
    for (std::size_t i = 0; i < state->name.size() && i < state->position.size(); ++i) now_[state->name[i]] = state->position[i];
    for (auto& arm : arms_) arm.hear(now_);
  }
  return other;
}

}  // namespace openarm::qt
