#pragma once
// 이 화면이 팔을 보내는 곳 (웹의 front/ArmWays.ts): 비치는 팔이 가는 길을 앞서 달려가 끝에서 기다린다. 빨강 = 거기로 가는 길이 없다
#include <QColor>
#include <QPainter>

#include <chrono>
#include <map>
#include <string>
#include <vector>

#include "srf_viz/core/connection.hpp"
#include "srf_viz/qt/robot_model.hpp"
#include "srf_viz/qt/scene_view.hpp"
#include "viz/core/arm_mover.hpp"
#include "viz/qt/arm_view/arm_handle.hpp"

namespace openarm::qt {

class ArmWays {
 public:
  static constexpr QRgb kGhost = 0xff6aa9ff, kNoWay = 0xffff6b6b;

  ArmWays(ArmMover& mover, srf_viz::qt::RobotModel& robot);  // 둘 다 이것보다 오래 산다

  // 궤적의 그 때의 관절값. 제어기가 가는 대로 점 사이는 곧게
  [[nodiscard]] static srf_manipulation::Joints at(const srf_engine::msgs::control::JointTrajectory& trajectory, double time);
  // 손이 지나는 길. 매끄러울 만큼만 고른다
  [[nodiscard]] static std::vector<srf_engine::msgs::Vector3> hand_way(const srf_engine::msgs::control::JointTrajectory& trajectory, const ArmHandle& arm);

  [[nodiscard]] srf_viz::qt::SceneView::Ghost ghost(const srf_manipulation::Pose& joints, QRgb color) { return {robot_.moved_links(joints), QColor(color)}; }
  [[nodiscard]] std::vector<srf_viz::qt::SceneView::Ghost> ghosts();  // 가는 중인 궤적과 길이 없던 자세
  void draw(QPainter& painter, const srf_viz::qt::SceneView& scene, const std::string& root, const std::vector<ArmHandle>& arms);

 private:
  using Clock = std::chrono::steady_clock;
  struct Way {
    std::int64_t plan = 0;
    std::vector<srf_engine::msgs::Vector3> points;
  };

  ArmMover& mover_;
  srf_viz::qt::RobotModel& robot_;
  std::map<std::string, Way> ways_;  // 제어기 → 그린 길
  std::vector<srf_manipulation::Pose> no_way_;
  Clock::time_point no_way_until_{};
  srf_viz::core::Connection told_;
};

}  // namespace openarm::qt
