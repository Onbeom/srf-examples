#pragma once
// 로봇에 단 카메라 하나가 한 순간에 볼 것: 시뮬레이션 스레드에서 베껴 오고, 그리는 것은 부른 스레드가 한다
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "camera/link_camera.hpp"
#include "engine/picking/item_source.hpp"
#include "robot_station.hpp"
#include "srf_simulator/render/scene_renderer.hpp"
#include "view/robot_figure.hpp"

namespace openarm_recycling {

class SceneEye {
 public:
  struct Scene {
    std::vector<srf_simulator::render::Instance> instances;
    srf_simulator::render::Camera camera;
    RobotFigure::Poses links;        // 이 로봇의 링크들 (월드)
    std::vector<BeltItem> items;     // 그때 있던 물건들
    double time = 0.0;               // s
  };
  // 모두 이것보다 오래 산다
  SceneEye(srf_simulator::Simulator& simulator, const std::vector<std::unique_ptr<RobotStation>>& robots, const RobotStation& robot, const RobotFigure& figure, LinkCamera camera, const ItemSource& known) : simulator_(simulator), robots_(robots), robot_(robot), figure_(figure), camera_(std::move(camera)), known_(known) {}
  [[nodiscard]] std::optional<Scene> look() const;  // 없으면 시뮬레이션이 섰다
  [[nodiscard]] static srf_simulator::render::Frame draw(const Scene& scene, const srf_simulator::render::Lighting& light);

 private:
  srf_simulator::Simulator& simulator_;
  const std::vector<std::unique_ptr<RobotStation>>& robots_;
  const RobotStation& robot_;
  const RobotFigure& figure_;
  const LinkCamera camera_;
  const ItemSource& known_;
};

}  // namespace openarm_recycling
