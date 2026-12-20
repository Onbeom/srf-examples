// rgbd-slam ws 의 시뮬레이터: 손에 든 RealSense (+ 라즈베리파이) 로 큰 사무실을 걸으며 SLAM 한다 (진실 화면 창이 뜬다, --headless 면 창 없이).
//   월드 · 렌더 · 진실 화면 · 시뮬 카메라 는 전부 라이브러리 것이다 (tests/simulator 와 같은 짜임):
//     srf-simulator  worlds::OfficeWorld (사무실 30 × 18 m) · robots::Drone (손에 든 몸, 벽에 막히고 자유롭게 걷는다) · SceneWindow (진실 화면)
//     realsense-srf/sim  SimulatedRealSense — engine 에 넣으면 실기와 같은 RealSenseNode 가 탄다
//   robots/     handheld: 손에 든 카메라 (odom · IMU 는 쓰지 않는다)    walker.hpp  걷는 사람 (웨이포인트 + 손 흔들림)
//   엔진 (RealSenseNode · 재구성 · cartographer · 지도 노드 …) 은 ../engine 이 띄운다 — 여기는 장치만 만들어 넣는다.
//   토픽: cmd_vel_teleop (Viz 텔레옵 · 창의 키보드 → twist_mux → cmd_vel → 몸) · sim/truth (진실 자세 JSON — walk_check 가 SLAM 추정과 비교한다)
#include <QApplication>
#include <QTimer>

#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "realsense_sim_panel.hpp"
#include "realsense_srf/sim/simulated_realsense.hpp"
#include "robots/robot.hpp"
#include "srf_engine/app.hpp"
#include "srf_engine/msgs.hpp"
#include "srf_engine/time/time.hpp"
#include "srf_engine/util/args.hpp"
#include "srf_simulator/render/scene_source.hpp"
#include "srf_simulator/robots/drone/drone.hpp"
#include "srf_simulator/runner.hpp"
#include "srf_simulator/scene/scene_view.hpp"
#include "srf_simulator/scene/shared_scene.hpp"
#include "srf_simulator/simulator.hpp"
#include "srf_simulator/worlds/office_world.hpp"
#include "walker.hpp"

#ifndef RGBD_SLAM_MAPS_DIR  // CMake 가 이 ws 의 절대 경로로 넣는다
#define RGBD_SLAM_MAPS_DIR "artifacts/maps"
#endif

namespace {
constexpr double kHoldHeight = 1.3;  // 손 높이 (바닥에서, m)
constexpr double kVoxel = 0.1;       // 3D 지도 칸 (m) — 30 × 18 m 사무실이라 크게 (map_surface 메시지가 4 MiB 를 넘지 않게)
}  // namespace

int main(int argc, char** argv) {
  using namespace srf_engine;
  const Args args(argc, argv);
  if (args.help()) {
    std::printf("usage: rgbd_slam_simulator [--walk loop|once|off] [--speed-walk 0.6] [--walk-delay 5] [--port 9000] [--maps DIR]\n"
                "         [--no-visual] [--seed 42] [--speed 1] [--no-noise] [--headless] [--screenshot PATH]\n"
                "  --walk: 사람이 office 를 한 바퀴 걷는다 (loop = 계속 돈다, once = 한 바퀴 뒤 멈춘다, off = 키보드 · Viz 텔레옵으로만). 기본 loop\n"
                "  --no-visual: 시각 오도메트리를 끄고 depth 매칭만 (비교용)\n");
    return 0;
  }
  const int port = args.get("--port", 9000);
  const std::string maps = args.get("--maps", std::string(RGBD_SLAM_MAPS_DIR));
  const auto seed = static_cast<std::uint32_t>(args.get("--seed", 42));
  const bool noisy = !args.flag("--no-noise");
  const bool headless = args.flag("--headless");
  const double speed = args.get("--speed", 1.0);  // 배속 (창의 도구줄로도 바꾼다)
  const std::string walk_mode = args.get("--walk", std::string("loop"));
  if (args.value("--screenshot")) qputenv("SRF_SIM_VIEW", "cpu");  // 창을 그림으로 저장할 때는 CPU 렌더러 (GPU 프레임버퍼는 grab 이 못 읽는다)

  std::unique_ptr<QApplication> application;
  sigset_t stop_signals;
  sigemptyset(&stop_signals);
  sigaddset(&stop_signals, SIGINT);
  sigaddset(&stop_signals, SIGTERM);
  if (headless) {
    pthread_sigmask(SIG_BLOCK, &stop_signals, nullptr);  // 스레드를 만들기 전에 막아 둔다: Ctrl-C · kill 은 아래 sigwait 가 받는다
  } else {
    application = std::make_unique<QApplication>(argc, argv);
  }

  Context::Options options;
  options.time_source = std::make_shared<SimulatedTimeSource>();
  options.name = "rgbd_slam_sim";
  options.network.name = options.name;
  options.network.host = "0.0.0.0";
  options.network.port = static_cast<std::uint16_t>(port);
  options.network.receive_remap["cmd_vel"] = "cmd_vel_teleop";  // 밖에서 온 cmd_vel 은 twist_mux 를 거친다 (recycling-ws 와 같다)
  App app(nullptr, options);
  Context& context = app.context();

  srf_simulator::worlds::OfficeWorld world;
  // 지도 원점 = 출발 자리: 벽면이 지도 칸의 경계에 걸리지 않게 2 cm 비킨다
  const RobotArgs robot_args{context, world, msgs::Pose2D{0.02, 0.02, 0.0}, noisy, args, kHoldHeight};
  SimRobot bot = make_handheld(robot_args);
  srf_simulator::SimulatorRobot* robot = bot.robot;
  if (bot.engine.robot_description.empty()) {
    std::fprintf(stderr, "URDF 를 읽지 못했다: %s\n", RGBD_SLAM_DESCRIPTION_DIR);
    return 1;
  }
  bot.engine.maps_directory = maps;
  bot.engine.surface_voxel_size = kVoxel;
  bot.engine.visual = !args.flag("--no-visual");

  // 사무실 빛: 천장 조명 아래 실내 (tests/simulator 와 같은 값) — 진실 화면 · 카메라가 같은 값을 쓴다
  srf_simulator::render::Lighting office_light;
  office_light.key = 0.55F;
  office_light.fill = 0.15F;
  office_light.sky = {0.62F, 0.62F, 0.64F};
  office_light.ground = {0.42F, 0.41F, 0.40F};
  realsense_srf::sim::SimulatedRealSenseOptions camera_options;  // 시뮬 RealSense D435: 손 몸의 카메라 자리 (Drone 의 CameraMount) 에 붙는다
  camera_options.urdf_text = bot.engine.robot_description;
  camera_options.urdf_dir = RGBD_SLAM_DESCRIPTION_DIR;
  camera_options.color_link = camera_options.depth_link = "camera_rgb_optical_frame";
  camera_options.noisy = noisy;
  camera_options.seed = seed;
  camera_options.lighting = office_light;
  realsense_srf::sim::SimulatedRealSense camera(camera_options);
  rgbd_slam::Engine engine(context, bot.engine, &camera);

  srf_simulator::SharedScene shared_scene;
  shared_scene.holonomic = true;
  shared_scene.view_distance = 14.0;
  shared_scene.lighting = office_light;
  Node ui(context, "sim_ui");  // 진실값 · 창의 조종을 낸다

  // 걷는 사람: 시뮬레이션 걸음마다 진실 자리로 다음 명령을 낸다 (--walk off 면 안 걷는다 — 키보드 · Viz 텔레옵)
  const bool walking = walk_mode != "off";
  walk::Walker walker(walk::office_route(), args.get("--speed-walk", 0.6), walk_mode != "once", args.get("--walk-delay", 5.0));
  auto* body = static_cast<srf_simulator::robots::Drone*>(robot);
  srf_simulator::Simulator simulator(context, world, *robot);
  simulator.add_plugin(camera);
  int step = 0;
  simulator.runner().add_listener([&](srf_simulator::World& current) {  // 100 Hz 걸음
    if (walking) body->set_command(walker.step(robot->pose.x, robot->pose.y, robot->pose.theta, current.time()));
    if (++step % 10 == 0) {  // 진실값 10 Hz
      char text[200];
      std::snprintf(text, sizeof(text), R"({"robot":{"x":%.4f,"y":%.4f,"z":%.4f,"yaw":%.5f},"walk":{"target":%zu,"laps":%d}})", robot->pose.x, robot->pose.y, robot->z, robot->pose.theta,
                    walker.target(), walker.laps());
      ui.publish("sim/truth", msgs::String{text});
    }
    const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    if (wall < shared_scene.next_wall) return;  // 화면에 넘기는 장면은 실시간 60 Hz 까지 (배속을 올려도)
    shared_scene.next_wall = wall + 1.0 / 60.0;
    std::vector<srf_simulator::render::Instance> instances, overhead;
    srf_simulator::render::add_basic_world_instances(current, instances, &overhead);
    srf_simulator::render::add_visual_instances(robot->state().visuals, -1, instances);
    std::lock_guard<std::mutex> lock(shared_scene.mutex);
    shared_scene.instances = std::move(instances);
    shared_scene.overhead = std::move(overhead);
  });
  simulator.start();
  simulator.runner().set_speed(speed);
  if (!engine.start()) {
    std::fprintf(stderr, "[rgbd_slam_sim] engine 시작 실패\n");
    return 1;
  }
  std::printf("[rgbd_slam_sim] 월드 office (3D 지도 칸 %.0f cm) · 걷기 %s\n", kVoxel * 100, walking ? walk_mode.c_str() : "off");
  std::printf("[rgbd_slam_sim] 손에 든 RealSense (높이 %.1f m) · peer 0.0.0.0:%d · 지도 폴더 %s\n", kHoldHeight, port, maps.c_str());
  std::printf("[rgbd_slam_sim] cartographer: points 만 (높이 %.2f ~ %.2f m 가 2D 지도로) · 시각 오도메트리 %s · odom 은 고정 (움직임을 모른다)\n", bot.engine.points_min_height,
              bot.engine.points_max_height, bot.engine.visual ? "켬" : "끔");
  std::printf("[rgbd_slam_sim] noise: camera[%s]\n", camera.noise_summary().c_str());
  std::fflush(stdout);

  if (headless) {
    int signal = 0;
    sigwait(&stop_signals, &signal);
  } else {  // 진실 화면 + 오른쪽 탭 (카메라 color · depth) — 키보드 (WASD) 는 cmd_vel_teleop 로
    srf_simulator::SceneWindow window(shared_scene, simulator.snapshots(), ui, "cmd_vel_teleop", nullptr, [&simulator](double next) { simulator.runner().set_speed(next); }, speed);
    window.setWindowTitle("rgbd-slam simulator — office");
    window.setAttribute(Qt::WA_ShowWithoutActivating);  // 켜질 때 포커스를 가져가지 않는다 (터미널에 치던 키가 창으로 가지 않게)
    window.set_simulation(&simulator.host());
    realsense_srf::sim::RealSenseSimUiPlugin camera_tab(&camera);
    window.add_plugin(camera_tab);
    window.resize(1500, 900);
    window.show();
    if (const auto path = args.value("--screenshot")) {  // 4 초 뒤 창을 그림으로 저장하고 끝낸다 (확인용)
      QTimer::singleShot(4000, &window, [&window, path] {
        window.grab().save(QString::fromStdString(*path));
        QApplication::quit();
      });
    }
    application->exec();
  }
  engine.stop();  // 카메라도 멈춘다
  simulator.stop();
  app.shutdown();
  return 0;
}
