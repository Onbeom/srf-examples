#pragma once
// 카메라들: 로봇에 달린 카메라의 자리 · 빛 · 노출을 흔들고, 장면을 찍어 그림과 정답 상자를 낸다
#include <map>
#include <string>
#include <vector>

#include "camera/picture.hpp"
#include "camera/link_camera.hpp"
#include "camera/shot.hpp"
#include "dice.hpp"
#include "scene/belt_scene.hpp"
#include "srf_simulator/render/scene_renderer.hpp"
#include "view/robot_figure.hpp"

namespace openarm_recycling::data_make {

constexpr int kRobot = 0;  // 번호 버퍼에서 로봇 (세상의 물건은 1 부터)

class CameraRig {
 public:
  CameraRig(const srf_engine::Json& cameras, const srf_engine::Json& line, const srf_engine::Json& light);  // cameras: 흔드는 폭 · line: configs/line.yaml (cameras · belt)
  [[nodiscard]] Shot aim(const std::string& camera, const RobotFigure& robot, const srf_simulator::render::Pose& base, const RobotFigure::Joints& joints, double raised, Dice& dice) const;  // raised: 받침대의 높이가 범위의 어디인가 (0 … 1)
  // robots: 로봇들의 조각 (벨트와 같이 흐르지 않는다). 그 번호는 kRobot
  [[nodiscard]] Picture take(const Shot& shot, const BeltScene& scene, const std::vector<srf_simulator::render::Instance>& robots) const;
  // 물건 하나 (id 의 조각들) 를 혼자 그렸을 때의 화소 수. 화면 밖으로 나간 몫도 센다 (사방으로 한 화면까지)
  [[nodiscard]] int whole(const Shot& shot, const std::vector<srf_simulator::render::Instance>& thing, int id) const;
  [[nodiscard]] const std::string& backend() const { return backend_; }  // 무엇으로 그렸나 ("cuda: …")

 private:
  [[nodiscard]] srf_simulator::render::Lighting lighting(Dice& dice) const;
  void draw(const Shot& shot, const std::vector<srf_simulator::render::Instance>& instances, srf_simulator::render::Frame& frame, bool ids) const;

  srf_engine::Json cameras_, light_;
  std::map<std::string, LinkCamera> mounted_;
  double top_;  // m: 벨트의 윗면
  mutable std::string backend_;
};

}  // namespace openarm_recycling::data_make
