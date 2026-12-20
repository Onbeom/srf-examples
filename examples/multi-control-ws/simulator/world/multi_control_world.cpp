#include "world/multi_control_world.hpp"

#include <algorithm>
#include <array>

#include "srf_simulator/objects/acrylic_wall/acrylic_maze.hpp"
#include "srf_simulator/objects/obstacle/obstacle.hpp"
#include "srf_simulator/render/scene_source.hpp"
#include "world/scene.hpp"

namespace multi_control::sim {

MultiControlWorld::MultiControlWorld() : world_instances_(build_world_instances()), balloon_(build_balloon_instances()) {
  constexpr double kLidar = 0.14;  // 이보다 낮으면 터틀봇의 라이다가 지나친다 (충돌은 한다)
  for (const auto& box : scene::world().boxes) {
    if (box.base > 0) continue;  // shortcut: 떠 있는 것 (열기구 바구니 · 풍선) 은 충돌이 없다 — 드론이 지나간다. 부딪혀야 하면 높이가 있는 벽으로 넣는다
    srf_simulator::Wall wall{box.x, box.y, box.hx, box.hy, box.h};
    wall.lidar_visible = box.h > kLidar;
    add_wall(wall);
  }
  if (scene::world().arena) {  // 경기장 벽: 분리수거 미로와 같은 아크릴 판 + 기둥 (충돌 상자는 위 boxes 로 이미 넣었다 — 같은 모양)
    srf_simulator::AcrylicMazeOptions maze_options;
    maze_options.wall_height = scene::world().top - 0.005;
    auto maze = srf_simulator::build_acrylic_maze(scene::world().maze, maze_options);
    for (auto& object : maze.objects) {
      const auto at = object->pose;
      add(std::move(object), at);
    }
  }
  for (const auto& roof : scene::world().roofs) add_wall(srf_simulator::Wall{roof.x, roof.y, roof.hx, roof.hy, roof.base + roof.rise});  // 지붕: 마루 높이의 상자로 막는다 (넉넉하게)
  if (scene::world().room) {
    srf_simulator::Wall ramp{scene::kRampX, scene::kRampY, scene::kRampHx, scene::kRampHy, scene::kRampHeight};
    ramp.lidar_visible = false;
    add_wall(ramp);
    add(std::make_unique<srf_simulator::CylinderObstacle>(scene::kMoundRadius, scene::kMoundHeight, std::array<double, 3>{0.25, 0.55, 0.25}),
        srf_engine::msgs::Pose2D{scene::kMoundX, scene::kMoundY, 0.0});
  }
  for (const auto& cyl : scene::world().cylinders)  // 원기둥 · 언덕: 원 충돌 (높이가 라이다 아래면 라이다는 못 본다)
    add(std::make_unique<srf_simulator::CylinderObstacle>(cyl.r, cyl.h, std::array<double, 3>{0.5, 0.5, 0.6}), srf_engine::msgs::Pose2D{cyl.x, cyl.y, 0.0});
  // 고정 물체 (아크릴 벽판 …) 의 모양: 움직이지 않으니 한 번 만들어 월드 모양에 더한다
  std::vector<srf_simulator::RobotVisual> visuals;
  for (const auto& object : objects()) {
    if (!object || !object->is_static) continue;
    visuals.clear();
    object->visuals(visuals);
    render::add_visual_instances(visuals, -1, world_instances_);
  }
}

void MultiControlWorld::add_robot_mesh(const srf_simulator::SimulatorRobot& robot, std::shared_ptr<const render::RobotMesh> mesh,
                                       std::function<std::map<std::string, double>()> joints) {
  robots_.push_back({&robot, std::move(mesh), std::move(joints)});
}

void MultiControlWorld::add_render_instances(std::vector<render::Instance>& out, bool) const {
  out.insert(out.end(), world_instances_.begin(), world_instances_.end());
  place_balloon(balloon_);
  out.insert(out.end(), balloon_.begin(), balloon_.end());
  // 로봇들: 카메라 시뮬은 자기 로봇을 한 번 더 그린다 (같은 자리 같은 메시 — 겹쳐도 그림은 같다).
  // ponytail: 자기 몸이 두 번 그려진다 (삼각형 수만큼 렌더가 더 든다) — 무거워지면 SceneSource 에 "뺄 로봇" 을 넘긴다
  for (const auto& draw : robots_) {
    const render::Pose lift = render::Pose::translation(0.0, 0.0, draw.robot->z);  // 드론: 떠 있는 높이
    const std::size_t begin = out.size();
    draw.mesh->add_instances(draw.robot->pose, draw.joints(), out);
    for (std::size_t i = begin; i < out.size(); ++i) out[i].pose = lift * out[i].pose;
  }
}

}  // namespace multi_control::sim
