#pragma once
// 줄을 정해 둔 자리 (configs/line.yaml 의 views) 나 로봇의 카메라 (cameras) 에서 보고 그림 파일로 쓴다. 화면은 필요 없다
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "belt_line.hpp"
#include "camera/link_camera.hpp"
#include "srf_simulator/render/scene_renderer.hpp"
#include "view/robot_figure.hpp"

namespace openarm_recycling {

class LineCamera {
 public:
  explicit LineCamera(BeltLine& line);
  [[nodiscard]] std::vector<std::string> views() const;  // whole …, 로봇의 카메라는 openarm_1_chest …
  [[nodiscard]] srf_simulator::render::Camera camera(const std::string& view) const;
  [[nodiscard]] const srf_simulator::render::Lighting& light() const { return light_; }
  void take(const std::string& view, const std::string& file, std::vector<srf_simulator::render::Instance> more = {}) const;  // 시뮬레이션이 서 있는 동안 부른다. more: 더 그릴 것

 private:
  BeltLine& line_;
  std::map<std::string, srf_simulator::render::Camera> fixed_;
  std::map<std::string, std::pair<const RobotStation*, LinkCamera>> mounted_;
  RobotFigure figure_;  // 두 로봇의 몸은 같다
  srf_simulator::render::Lighting light_;
};

}  // namespace openarm_recycling
