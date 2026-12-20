// rgbd-slam ws 의 시뮬레이터: 손에 든 RealSense (+ 라즈베리파이) 로 큰 사무실을 걸으며 SLAM 한다 (진실 화면 창이 뜬다, --headless 면 창 없이).
//   points-map-surface 와 같은 짜임 (recycling-ws 와 같다) 이되 바퀴 · 라이다 · 팔이 없다:
//   world/      월드 (scene.hpp 의 식 — office 가 기본) 를 scene_world 가 메시 · 텍스처로 만든다    render/  3D 렌더러 (CPU · GPU) — 진실 화면과 카메라가 같은 장면을 그린다
//   robots/     handheld: 손에 든 카메라 (몸은 자유롭게 걷는 srf_simulator::robots::Drone, odom · IMU 는 쓰지 않는다)    walker.hpp  걷는 사람 (웨이포인트 + 손 흔들림)
//   hardwares/  realsense (color · depth) 의 대역 — engine 에 넣으면 실기와 같은 RealSenseNode 가 탄다
//   view/ · panels/  진실 화면 + 창 (카메라 color · depth · 조종 단추)
//   엔진 (RealSenseNode · 재구성 · cartographer · 지도 노드 …) 은 ../engine 이 띄운다 — 여기는 장치만 만들어 넣는다.
//   토픽: cmd_vel_teleop (Viz 텔레옵 · 창의 키보드 → twist_mux → cmd_vel → 몸) · sim/truth (진실 자세 JSON — walk_check 가 SLAM 추정과 비교한다)
#include <QApplication>
#include <QImage>
#include <QLabel>
#include <QPixmap>
#include <QTimer>

#include <array>
#include <cmath>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <cstdlib>
#include <string>
#include <utility>

#include "hardwares/realsense/simulator_realsense.hpp"
#include "panels/camera_panel.hpp"
#include "panels/drive_panel.hpp"
#include "robots/robot.hpp"
#include "render/scene_renderer.hpp"
#include "view/scene_view.hpp"
#include "view/shared_scene.hpp"
#include "walker.hpp"
#include "world/scene.hpp"
#include "world/scene_world.hpp"

#ifndef RGBD_SLAM_MAPS_DIR  // CMake 가 이 ws 의 절대 경로로 넣는다
#define RGBD_SLAM_MAPS_DIR "artifacts/maps"
#endif
#include "srf_engine/app.hpp"
#include "srf_engine/msgs.hpp"
#include "srf_engine/qos.hpp"
#include "srf_engine/time/time.hpp"
#include "srf_engine/util/args.hpp"
#include "srf_simulator/objects/obstacle/obstacle.hpp"
#include "srf_simulator/robots/drone/drone.hpp"
#include "srf_simulator/runner.hpp"
#include "srf_simulator/simulator.hpp"

int main(int argc, char** argv) {
  using namespace srf_engine;
  const Args args(argc, argv);
  if (args.help()) {
    std::printf("usage: rgbd_slam_simulator [--world office|room|town] [--walk loop|once|off] [--speed-walk 0.6] [--walk-delay 5] [--port 9000] [--maps DIR]\n"
                "         [--no-visual] [--seed 42] [--speed 1] [--no-noise] [--headless] [--screenshot PATH]\n"
                "  --walk: 사람이 office 를 한 바퀴 걷는다 (loop = 계속 돈다, once = 한 바퀴 뒤 멈춘다, off = 키보드 · Viz 텔레옵으로만). 기본 loop\n"
                "  --no-visual: 시각 오도메트리를 끄고 depth 매칭만 (비교용)\n");
    return 0;
  }
  const std::string world_name = args.get("--world", std::string("office"));
  if (!scene::select(world_name)) {
    std::fprintf(stderr, "--world 는 office|room|town\n");
    return 2;
  }
  const int port = args.get("--port", 9000);
  const std::string maps = args.get("--maps", std::string(RGBD_SLAM_MAPS_DIR));
  const auto seed = static_cast<std::uint32_t>(args.get("--seed", 42));
  const bool noisy = !args.flag("--no-noise");
  const bool headless = args.flag("--headless");
  const double speed = args.get("--speed", 1.0);  // 배속 (창의 도구줄로도 바꾼다)
  const std::string walk_mode = args.get("--walk", std::string("loop"));
  namespace sim = rgbd_slam::sim;
  namespace render = rgbd_slam::sim::render;
  if (args.value("--screenshot")) qputenv("RGBD_SLAM_VIEW", "cpu");  // 창을 그림으로 저장할 때는 CPU 렌더러 (GPU 프레임버퍼는 grab 이 못 읽는다)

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

  srf_simulator::World world;
  for (const auto& box : scene::world().boxes) {
    if (box.base > 0) continue;
    world.add_wall(srf_simulator::Wall{box.x, box.y, box.hx, box.hy, box.h});
  }
  for (const auto& roof : scene::world().roofs) world.add_wall(srf_simulator::Wall{roof.x, roof.y, roof.hx, roof.hy, roof.base + roof.rise});
  if (scene::world().room) {
    srf_simulator::Wall ramp{scene::kRampX, scene::kRampY, scene::kRampHx, scene::kRampHy, scene::kRampHeight};
    world.add_wall(ramp);
    world.add(std::make_unique<srf_simulator::CylinderObstacle>(scene::kMoundRadius, scene::kMoundHeight, std::array<double, 3>{0.25, 0.55, 0.25}),
              msgs::Pose2D{scene::kMoundX, scene::kMoundY, 0.0});
  }
  for (const auto& cyl : scene::world().cylinders)  // 원기둥: 원 충돌 (높이가 눈높이보다 낮으면 몸은 지나가고 카메라만 본다)
    world.add(std::make_unique<srf_simulator::CylinderObstacle>(cyl.r, cyl.h, std::array<double, 3>{0.5, 0.5, 0.6}), msgs::Pose2D{cyl.x, cyl.y, 0.0});

  // 지도 원점 = 출발 자리: 벽면이 지도 칸의 경계에 걸리지 않게 2 cm 비킨다
  const RobotArgs robot_args{context, world, msgs::Pose2D{0.02, 0.02, 0.0}, noisy, args, scene::world().drone_altitude};
  SimRobot bot = make_handheld(robot_args);
  srf_simulator::SimulatorRobot* robot = bot.robot;
  if (bot.engine.robot_description.empty()) {
    std::fprintf(stderr, "URDF 를 읽지 못했다: %s\n", RGBD_SLAM_DESCRIPTION_DIR);
    return 1;
  }
  bot.engine.maps_directory = maps;
  bot.engine.surface_voxel_size = scene::world().voxel;
  bot.engine.visual = !args.flag("--no-visual");
  bot.engine.camera_color_hfov_deg = bot.engine.camera_depth_hfov_deg = sim::SimulatorRealSense::kHfovDeg;
  bot.engine.camera_depth_vfov_deg = sim::SimulatorRealSense::vfov_deg();
  sim::SimulatorRealSense camera(noisy, seed);
  rgbd_slam::Engine engine(context, bot.engine, &camera);

  // 장면: 월드 (한 번 만든다) + 손에 든 장치 (URDF 메시). 진실 화면과 카메라가 같이 쓴다
  const std::vector<render::Instance> world_instances = sim::build_world_instances();
  const render::RobotMesh robot_mesh(bot.engine.robot_description, std::string(RGBD_SLAM_DESCRIPTION_DIR));
  sim::SharedScene shared_scene;
  shared_scene.holonomic = true;
  shared_scene.lidar = false;
  shared_scene.view_distance = scene::world().office ? 14.0 : 9.0;
  Node ui(context, "sim_ui");  // 진실값 · 창의 조종을 낸다

  // 걷는 사람: 시뮬레이션 걸음마다 진실 자리로 다음 명령을 낸다 (--walk off 면 안 걷는다 — 키보드 · Viz 텔레옵)
  const bool walking = walk_mode != "off" && scene::world().office;
  walk::Walker walker(walk::office_route(), args.get("--speed-walk", 0.6), walk_mode != "once", args.get("--walk-delay", 5.0));
  auto* body = static_cast<srf_simulator::robots::Drone*>(robot);
  srf_simulator::Simulator simulator(context, world, *robot);
  int step = 0;
  simulator.runner().add_listener([&](srf_simulator::World& current) {  // 100 Hz 걸음
    if (walking) body->set_command(walker.step(robot->pose.x, robot->pose.y, robot->pose.theta, current.time()));
    const bool sense = ++step % 10 == 0;  // 카메라 · 진실값 10 Hz
    const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    const bool show = wall >= shared_scene.next_wall;  // 화면에 넘기는 장면은 실시간 60 Hz 까지 (배속을 올려도)
    if (!sense && !show) return;
    const auto joints = bot.joints();
    const render::Pose lift = render::Pose::translation(0.0, 0.0, robot->z);  // 손 높이
    std::vector<render::Instance> instances = world_instances;
    const std::size_t robot_begin = instances.size();
    robot_mesh.add_instances(robot->pose, joints, instances);
    for (std::size_t i = robot_begin; i < instances.size(); ++i) instances[i].pose = lift * instances[i].pose;
    if (sense) {
      camera.capture(instances, lift * robot_mesh.link_pose("camera_rgb_optical_frame", robot->pose, joints), current.time());  // 토픽 · 포인트 클라우드는 RealSenseNode 가
      char text[200];
      std::snprintf(text, sizeof(text), R"({"robot":{"x":%.4f,"y":%.4f,"z":%.4f,"yaw":%.5f},"walk":{"target":%zu,"laps":%d}})", robot->pose.x, robot->pose.y, robot->z, robot->pose.theta,
                    walker.target(), walker.laps());
      ui.publish("sim/truth", msgs::String{text});
    }
    if (show) {
      shared_scene.next_wall = wall + 1.0 / 60.0;
      std::lock_guard<std::mutex> lock(shared_scene.mutex);
      shared_scene.instances = std::move(instances);
    }
  });
  simulator.start();
  simulator.runner().set_speed(speed);
  if (!engine.start()) {
    std::fprintf(stderr, "[rgbd_slam_sim] engine 시작 실패\n");
    return 1;
  }
  std::printf("[rgbd_slam_sim] 월드 %s (3D 지도 칸 %.0f cm) · 걷기 %s\n", world_name.c_str(), scene::world().voxel * 100, walking ? walk_mode.c_str() : "off");
  std::printf("[rgbd_slam_sim] 손에 든 RealSense (높이 %.1f m) · peer 0.0.0.0:%d · 지도 폴더 %s\n", scene::world().drone_altitude, port, maps.c_str());
  std::printf("[rgbd_slam_sim] cartographer: points 만 (높이 %.2f ~ %.2f m 가 2D 지도로) · 시각 오도메트리 %s · odom 은 고정 (움직임을 모른다)\n", bot.engine.points_min_height,
              bot.engine.points_max_height, bot.engine.visual ? "켬" : "끔");
  std::printf("[rgbd_slam_sim] noise: camera[%s]\n", camera.noise_summary().c_str());
  std::fflush(stdout);

  if (headless) {
    int signal = 0;
    sigwait(&stop_signals, &signal);
  } else {  // 진실 화면 + 오른쪽 패널 (카메라 color · depth, 조종 단추)
    std::vector<QWidget*> panels{new CameraPanel(camera, bot.camera_title), new DrivePanel(ui, true)};
    auto* camera_view = new QLabel;  // 도구줄의 CAM (C): 진실 화면 ↔ 카메라 영상 크게
    camera_view->setMinimumSize(640, 480);
    camera_view->setAlignment(Qt::AlignCenter);
    camera_view->setStyleSheet("background:#000;color:#ddd;");
    auto* camera_timer = new QTimer(camera_view);
    QObject::connect(camera_timer, &QTimer::timeout, camera_view, [&camera, camera_view] {
      if (const auto frame = camera.snapshot_color()) {
        const QImage source(frame->data.data(), static_cast<int>(frame->width), static_cast<int>(frame->height), static_cast<int>(frame->step), QImage::Format_RGB888);
        camera_view->setPixmap(QPixmap::fromImage(source.copy()).scaled(camera_view->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
      }
    });
    camera_timer->start(50);
    sim::SimulatorWindow window(shared_scene, simulator.snapshots(), ui, "cmd_vel_teleop", panels, camera_view,
                                [&simulator](double next) { simulator.runner().set_speed(next); }, speed);
    window.setWindowTitle(QString::fromStdString("rgbd-slam simulator — " + world_name));
    window.setAttribute(Qt::WA_ShowWithoutActivating);  // 켜질 때 포커스를 가져가지 않는다 (터미널에 치던 키가 창으로 가지 않게)
    window.show();
    if (const auto path = args.value("--screenshot")) {  // 4 초 뒤 창을 그림으로 저장하고 끝낸다 (확인용)
      QTimer::singleShot(4000, &window, [&window, path] {
        window.grab().save(QString::fromStdString(*path));
        QApplication::quit();
      });
    }
    application->exec();
  }
  engine.stop();
  simulator.stop();
  app.shutdown();
  return 0;
}
