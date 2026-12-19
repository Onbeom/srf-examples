#pragma once
// 이 ws 의 월드: srf-simulator World (벽 · 원기둥 충돌 — 라이다 · 로봇이 부딪힌다) + 렌더 장면 (render::SceneSource).
//   장면 = 고른 월드의 모양 (scene_world: 바닥 굴곡 · 무늬 있는 상자 …) + 열기구 + 올린 로봇들 (URDF 메시, 지금 관절값 · 높이).
//   카메라 시뮬 (realsense-srf/sim) 과 진실 화면이 이 같은 장면을 그린다 — 로봇끼리 서로의 카메라에 보인다.
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "srf_simulator/render/scene_renderer.hpp"
#include "srf_simulator/render/scene_source.hpp"
#include "srf_simulator/robot.hpp"
#include "srf_simulator/world.hpp"
#include "world/scene_world.hpp"

namespace multi_control::sim {

class MultiControlWorld final : public srf_simulator::World, public render::SceneSource {
 public:
  MultiControlWorld();  // 고른 월드 (scene::select) 의 벽 · 원기둥 · 경사로 충돌과 모양을 만든다

  // 장면에 그릴 로봇 (몸 · URDF 메시 · 관절값). 월드가 로봇을 가지지는 않는다 (World::add 로 넣은 그 로봇)
  void add_robot_mesh(const srf_simulator::SimulatorRobot& robot, std::shared_ptr<const render::RobotMesh> mesh,
                      std::function<std::map<std::string, double>()> joints);

  // 시뮬레이션 스레드: 월드 모양 + 열기구 + 로봇들
  void add_render_instances(std::vector<render::Instance>& out, bool truth = false) const override;

 private:
  struct RobotDraw {
    const srf_simulator::SimulatorRobot* robot;
    std::shared_ptr<const render::RobotMesh> mesh;
    std::function<std::map<std::string, double>()> joints;
  };
  std::vector<render::Instance> world_instances_;  // 움직이지 않는 것 (한 번 만든다)
  mutable std::vector<render::Instance> balloon_;  // 열기구 (scene::move_balloon 으로 옮긴다)
  std::vector<RobotDraw> robots_;
};

}  // namespace multi_control::sim
