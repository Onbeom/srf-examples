// 시뮬레이터의 이동 매니퓰레이터 몸 (진실) 에서 URDF 를 한 번 뽑아 파일로 쓴다.
//   사용: generate_mobile_manipulator_urdf [출력 경로]  (기본: tests/simulator/artifacts/urdf/mobile_manipulator.urdf)
//   뽑은 파일은 작업 (엔진 · srf · ROS 2) 쪽의 로봇 설명 — 그 뒤로 진실과 따로 고쳐도 된다. 다시 뽑으면 덮어쓴다.
#include <cstdio>
#include <fstream>
#include <memory>
#include <string>

#include "robots/mobile_manipulator/mobile_manipulator.hpp"
#include "srf_simulator/robots/urdf_export.hpp"
#include "srf_simulator/world.hpp"

int main(int argc, char** argv) {
  const std::string path = argc > 1 ? argv[1] : std::string(SRF_SCENARIO_URDF_DIR) + "/mobile_manipulator.urdf";
  srf_simulator::World world;
  world.enable_physics();
  world.add(std::make_unique<scenario::MobileManipulator>(srf_simulator::RobotConfig{}), srf_engine::msgs::Pose2D{0.0, 0.0, 0.0});
  world.step(0.002);  // 첫 tick 에 몸을 MuJoCo 에 붙인다
  const std::string urdf = srf_simulator::robots::export_urdf(world.physics()->model(), "mm_base", "mobile_manipulator");
  if (urdf.empty()) {
    std::fprintf(stderr, "몸을 찾지 못했다 (mm_base)\n");
    return 1;
  }
  std::ofstream(path) << urdf;
  std::printf("[urdf] %s (%zu bytes)\n", path.c_str(), urdf.size());
  return 0;
}
