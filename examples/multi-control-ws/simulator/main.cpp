// multi-control ws 의 시뮬레이터 (진실 화면 창이 뜬다, --headless 면 창 없이). recycling-ws 와 같은 짜임이되 독립 프로젝트:
//   world/      월드 (scene.hpp 의 식 — 굴곡 있는 바닥 · 무늬 있는 벽 · 상자 · 기둥 — 을 scene_world 가 메시 · 텍스처로 만든다)
//   render/     3D 렌더러 (메시 · 재질 · 텍스처, CPU · GPU) — 진실 화면과 카메라가 같은 장면 · 같은 렌더러로 그린다. 로봇은 URDF 의 메시 (카메라에 자기 몸도 보인다)
//   hardwares/  실기 장치의 대역 (recycling-ws 와 같다): opencr (바퀴 · IMU · 팔) · lds03 (2D 라이다) · realsense (color · depth) — engine 에 넣으면
//               실기와 같은 드라이버 노드 (OpenCrNode · Lds03Node · RealSenseNode) 가 탄다. lidar3d 는 드라이버가 없어 클라우드를 바로 낸다
//   robots/     로봇마다 파일 하나 (robots/robot.hpp 의 SimRobot 을 만든다 — 모델 · 드라이버 노드 · 센서 자리 · engine 설정):
//                 turtlebot (기본)       TurtleBot3: 2D 라이다 (scan) + 카메라. cartographer 는 scan + points
//                 turtlebot-camera       TurtleBot3 에서 2D 라이다를 뺀 것: 카메라만. cartographer 는 points 만 (collision_monitor 없음)
//                 turtlebot-manipulator  TurtleBot3 + 팔: 2D 라이다 + 그리퍼 위 카메라 (팔을 움직이면 카메라가 따라간다)
//                 drone                  드론: 카메라만. cartographer 는 points 만
//                 drone-lidar            드론: 3D 라이다 (lidar/points) + 카메라. cartographer 는 라이다 클라우드를 points 입력으로 받는다
//   view/       진실 화면 (GPU, 없으면 CPU) + 창 (배속 · 일시정지 · 카메라 화면 전환)        panels/  창 오른쪽: 카메라 (color · depth) · 조종 단추 · 팔
//   드라이버 노드 · 로봇 스택 (controller_manager · EKF · twist_mux · 재구성 · cartographer · 지도 노드 …) 은 ../engine 이 띄운다 — 여기는 장치만 만들어 넣는다
//   토픽: cmd_vel_teleop (Viz 텔레옵 · 창의 키보드 · 단추 → twist_mux → cmd_vel) · sim/truth (진실 자세 JSON — sim_check 가 본다)
#include <QApplication>
#include <unistd.h>
#include <QImage>
#include <QLabel>
#include <QPixmap>
#include <QTimer>

#include <array>
#include <cmath>
#include <condition_variable>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <mutex>
#include <optional>
#include <cstdlib>
#include <string>
#include <thread>
#include <utility>

#include "hardwares/lidar3d/simulator_lidar3d.hpp"
#include "hardwares/realsense/simulator_realsense.hpp"
#include "panels/camera_panel.hpp"
#include "panels/drive_panel.hpp"
#include "robots/robot.hpp"
#include "render/scene_renderer.hpp"
#include "view/scene_view.hpp"
#include "view/shared_scene.hpp"
#include "world/scene.hpp"
#include "world/scene_world.hpp"

#ifndef MULTI_CONTROL_MAPS_DIR  // CMake 가 이 ws 의 절대 경로로 넣는다
#define MULTI_CONTROL_MAPS_DIR "artifacts/maps"
#endif
#include "srf_engine/app.hpp"
#include "srf_engine/msgs.hpp"
#include "srf_engine/qos.hpp"
#include "srf_engine/time/time.hpp"
#include "srf_engine/util/args.hpp"
#include "srf_simulator/objects/obstacle.hpp"
#include "srf_simulator/runner.hpp"
#include "srf_simulator/simulator.hpp"
#include "engine/robot_name.hpp"

int main(int argc, char** argv) {
  using namespace srf_engine;
  const Args args(argc, argv);
  if (args.help()) {
    std::printf("usage: multi_control_simulator [--robot turtlebot|turtlebot-camera|turtlebot-manipulator|drone|drone-lidar] [--world room|town] [--altitude M] [--port 9000] [--name 로봇이름] [--maps DIR]\n"
                "         [--points-topic NAME|\"\"] [--points-min-height 0.05] [--points-max-height 0.5] [--seed 42] [--speed 1] [--no-noise] [--headless] [--screenshot PATH]\n"
                "  --points-min-height · --points-max-height: 3D 점 중 이 높이 구간 (바닥에서, m) 만 2D 지도의 장애물이 된다\n");
    return 0;
  }
  const std::string kind = args.get("--robot", std::string("turtlebot"));
  if (kind != "turtlebot" && kind != "turtlebot-camera" && kind != "turtlebot-manipulator" && kind != "drone" && kind != "drone-lidar") {
    std::fprintf(stderr, "--robot 은 turtlebot|turtlebot-camera|turtlebot-manipulator|drone|drone-lidar\n");
    return 2;
  }
  const bool flies = kind == "drone" || kind == "drone-lidar";
  const std::string world_name = args.get("--world", std::string(flies ? "town" : "room"));  // 드론은 지붕 · 빌딩이 있는 마을, 바퀴 로봇은 방
  if (!scene::select(world_name)) {
    std::fprintf(stderr, "--world 는 room|town\n");
    return 2;
  }
  const int port = args.get("--port", 9000);
  const std::string maps = args.get("--maps", std::string(MULTI_CONTROL_MAPS_DIR));  // 기본: 이 ws 의 artifacts/maps (recycling-ws 와 같은 자리)
  const auto seed = static_cast<std::uint32_t>(args.get("--seed", 42));
  const bool noisy = !args.flag("--no-noise");
  const bool headless = args.flag("--headless");
  const double speed = args.get("--speed", 1.0);  // 배속 (창의 도구줄로도 바꾼다)
  namespace sim = multi_control::sim;
  namespace render = multi_control::sim::render;
  if (args.value("--screenshot")) qputenv("MULTI_CONTROL_VIEW", "cpu");  // 창을 그림으로 저장할 때는 CPU 렌더러 (GPU 프레임버퍼는 grab 이 못 읽는다)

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
  // 앱 이름 = 로봇 이름: --name > $SRF_ROBOT_NAME > $HOSTNAME (engine/robot_name.hpp)
  //   shortcut: 한 PC 에서 시뮬레이터를 둘 띄우면 호스트명이 같다 — 그때는 --name 으로 구분한다
  options.name = multi_control::robot_name(args.get("--name", std::string()));
  options.network.name = options.name;
  options.network.host = "0.0.0.0";
  options.network.port = static_cast<std::uint16_t>(port);
  options.network.receive_remap["cmd_vel"] = "cmd_vel_teleop";
  // 실기 로봇처럼 viz 서버로 붙어 간다 (recycling-ws/engine/run.cpp 와 같은 변수) — 예: SRF_VIZ_SERVER=127.0.0.1:9100
  if (const char* server = std::getenv("SRF_VIZ_SERVER"); server != nullptr && *server != '\0') options.network.servers.push_back(server);  // 밖에서 온 cmd_vel 은 twist_mux 를 거친다 (recycling-ws 와 같다)
  App app(nullptr, options);
  Context& context = app.context();

  srf_simulator::World world;
  constexpr double kLidar = 0.14;  // 이보다 낮으면 터틀봇의 라이다가 지나친다 (충돌은 한다)
  for (const auto& box : scene::world().boxes) {
    if (box.base > 0) continue;  // shortcut: 떠 있는 것 (열기구 바구니 · 풍선) 은 충돌이 없다 — 드론이 지나간다. 부딪혀야 하면 높이가 있는 벽으로 넣는다
    srf_simulator::Wall wall{box.x, box.y, box.hx, box.hy, box.h};
    wall.lidar_visible = box.h > kLidar;
    world.add_wall(wall);
  }
  for (const auto& roof : scene::world().roofs) world.add_wall(srf_simulator::Wall{roof.x, roof.y, roof.hx, roof.hy, roof.base + roof.rise});  // 지붕: 마루 높이의 상자로 막는다 (넉넉하게)
  if (scene::world().room) {
    srf_simulator::Wall ramp{scene::kRampX, scene::kRampY, scene::kRampHx, scene::kRampHy, scene::kRampHeight};
    ramp.lidar_visible = false;
    world.add_wall(ramp);
    world.add(std::make_unique<srf_simulator::CylinderObstacle>(scene::kMoundRadius, scene::kMoundHeight, std::array<double, 3>{0.25, 0.55, 0.25}),
              msgs::Pose2D{scene::kMoundX, scene::kMoundY, 0.0});
  }
  for (const auto& cyl : scene::world().cylinders)  // 원기둥 · 언덕: 원 충돌 (높이가 라이다 아래면 라이다는 못 본다)
    world.add(std::make_unique<srf_simulator::CylinderObstacle>(cyl.r, cyl.h, std::array<double, 3>{0.5, 0.5, 0.6}), msgs::Pose2D{cyl.x, cyl.y, 0.0});

  // 로봇: 로봇마다의 파일 (robots/) 이 모델 · 드라이버 노드 · 센서 자리 · engine 설정을 만든다. 지도 원점 = 출발 자리: 벽면이 지도 칸의 경계에 걸리지 않게 2 cm 비킨다
  const RobotArgs robot_args{context, world, msgs::Pose2D{0.02, 0.02, 0.0}, noisy, args};
  SimRobot sim_robot = kind == "turtlebot" || kind == "turtlebot-camera" ? make_turtlebot(robot_args) : kind == "turtlebot-manipulator" ? make_turtlebot_manipulator(robot_args) : make_drone(robot_args, kind == "drone-lidar");
  // 라이다 장치를 engine 에 안 넣는다 (URDF 의 라이다 모양은 그대로 보인다). 장치는 살려 둔다 — 로봇 모델이 스캔을 그리로 넘긴다
  const std::unique_ptr<lds03_srf::LdsDevice> unused_lidar = kind == "turtlebot-camera" ? std::move(sim_robot.lidar) : nullptr;
  srf_simulator::SimulatorRobot* robot = sim_robot.robot;
  if (sim_robot.engine.robot_description.empty()) {
    std::fprintf(stderr, "URDF 를 읽지 못했다: %s\n", SRF_SIMULATOR_DATA);
    return 1;
  }
  // engine: 로봇이 정한 설정에 지도 폴더 · 카메라 화각 · 명령줄에서 바꾼 것만 더하고, 대역 장치를 넣는다
  SimRobot& bot = sim_robot;
  bot.engine.maps_directory = maps;
  if (const auto topic = args.value("--points-topic")) bot.engine.points_topic = *topic;  // "" = 클라우드를 안 쓴다 (터틀봇의 라이다만 — 비교용)
  bot.engine.surface_voxel_size = scene::world().voxel;
  if (flies && !scene::world().room) bot.engine.points_min_height = 0.2, bot.engine.points_max_height = 3.0;  // 마을 위의 드론: 바닥은 빼고 집 · 빌딩 벽이 2D 지도가 된다
  bot.engine.points_min_height = args.get("--points-min-height", bot.engine.points_min_height);
  bot.engine.points_max_height = args.get("--points-max-height", bot.engine.points_max_height);
  bot.engine.camera_color_hfov_deg = bot.engine.camera_depth_hfov_deg = sim::SimulatorRealSense::kHfovDeg;
  bot.engine.camera_depth_vfov_deg = sim::SimulatorRealSense::vfov_deg();
  sim::SimulatorRealSense camera(noisy, seed);
  SimulatorLidar3d lidar(noisy, seed);
  multi_control::Engine engine(context, bot.opencr.get(), bot.lidar.get(), bot.engine, &camera);

  // 장면: 월드 (한 번 만든다) + 로봇 (URDF 메시, 걸음마다 관절값으로 놓는다). 진실 화면과 카메라가 같이 쓴다
  const std::vector<render::Instance> world_instances = sim::build_world_instances();
  std::vector<render::Instance> balloon = sim::build_balloon_instances();  // 옮길 수 있다 (걸음 스레드만 만진다)
  const render::RobotMesh robot_mesh(bot.engine.robot_description, std::string(MULTI_CONTROL_DESCRIPTION_DIR) + "/turtlebot3_description/urdf");
  sim::SharedScene shared_scene;
  shared_scene.holonomic = bot.holonomic;
  shared_scene.lidar = bot.lidar != nullptr;
  shared_scene.edit = [](const std::string& json) {  // Ctrl+마우스 (view/scene_edit): 이 ws 에서 옮길 수 있는 것은 열기구뿐 (끌기 = 자리 · Shift+끌기 = 높이)
    if (json.find("\"id\":" + std::to_string(sim::kBalloonId)) == std::string::npos || json.find("\"hold\":false") != std::string::npos) return;
    const auto number = [&json](const std::string& key) -> std::optional<double> {
      const auto at = json.find("\"" + key + "\":");
      if (at == std::string::npos) return std::nullopt;
      return std::strtod(json.c_str() + at + key.size() + 3, nullptr);
    };
    scene::move_balloon(number("x"), number("y"), number("z"));
  };
  if (!scene::world().room) shared_scene.view_distance = 9.0;  // 마을: 지붕 · 빌딩이 한눈에 들어오게
  Node ui(context, "sim_ui");  // 진실값 · 3D 라이다 · 창의 조종을 낸다
  // sim/balloon: 열기구 옮기기 ({"id":9000,"x":…,"y":…,"z":…} — 창의 Ctrl+끌기와 같은 길). sim_check 가 옮긴 물체 자국을 본다
  const auto balloon_subscription = ui.subscribe<msgs::String>("sim/balloon", [&shared_scene](const msgs::String& m) { shared_scene.edit(m.data); });

  // 3D 라이다는 자기 스레드에서 쏜다 (한 바퀴에 수십 ms — 시뮬레이션 걸음을 막지 않게): 걸음이 자리 · 시각을 넘기고, 밀리면 최신 것만 남는다
  struct Shot {
    SimulatorLidar3d::Mount lidar;
    double stamp = 0.0;
  };
  std::mutex shot_mutex;
  std::condition_variable shot_ready;
  std::optional<Shot> shot;
  bool lidar_stop = false;
  std::thread lidar_thread([&] {
    for (;;) {
      std::unique_lock<std::mutex> lock(shot_mutex);
      shot_ready.wait(lock, [&] { return shot.has_value() || lidar_stop; });
      if (lidar_stop) return;
      const Shot now = *shot;
      shot.reset();
      lock.unlock();
      ui.publish("lidar/points", lidar.scan(now.lidar, now.stamp), QOS_SENSOR_DATA);
    }
  });
  srf_simulator::Simulator simulator(context, world, *robot);
  int step = 0;
  simulator.runner().add_listener([&](srf_simulator::World& current) {  // 100 Hz 걸음
    const bool sense = ++step % 10 == 0;  // 카메라 · 3D 라이다 · 진실값 10 Hz
    const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    const bool show = wall >= shared_scene.next_wall;  // 화면에 넘기는 장면은 실시간 60 Hz 까지 (배속을 올려도)
    if (!sense && !show) return;
    const auto joints = bot.joints();
    const render::Pose lift = render::Pose::translation(0.0, 0.0, robot->z);  // 드론: 떠 있는 높이
    std::vector<render::Instance> instances = world_instances;
    sim::place_balloon(balloon);
    instances.insert(instances.end(), balloon.begin(), balloon.end());
    const std::size_t robot_begin = instances.size();
    robot_mesh.add_instances(robot->pose, joints, instances);
    for (std::size_t i = robot_begin; i < instances.size(); ++i) instances[i].pose = lift * instances[i].pose;
    if (sense) {
      camera.capture(instances, lift * robot_mesh.link_pose("camera_rgb_optical_frame", robot->pose, joints), current.time());  // 토픽 · 포인트 클라우드는 RealSenseNode 가
      if (bot.lidar3d) {
        {
          std::lock_guard<std::mutex> lock(shot_mutex);
          shot = Shot{SimulatorLidar3d::Mount{robot->pose.x, robot->pose.y, robot->z + 0.07, robot->pose.theta}, current.time()};
        }
        shot_ready.notify_one();
      }
      char text[200];
      std::snprintf(text, sizeof(text), R"({"robot":{"x":%.4f,"y":%.4f,"z":%.4f,"yaw":%.5f}})", robot->pose.x, robot->pose.y, robot->z, robot->pose.theta);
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
    std::fprintf(stderr, "[multi_control_sim] engine 시작 실패\n");
    return 1;
  }
  std::printf("[multi_control_sim] 월드 %s (3D 지도 칸 %.0f cm)\n", world_name.c_str(), scene::world().voxel * 100);
  std::printf("[multi_control_sim] 로봇 %s · peer 0.0.0.0:%d · 지도 폴더 %s\n", kind.c_str(), port, maps.c_str());
  std::printf("[multi_control_sim] cartographer: scan=%s points=%s (높이 %.2f ~ %.2f m 가 2D 지도로)\n", !bot.lidar || bot.engine.scan_topic.empty() ? "(끔)" : bot.engine.scan_topic.c_str(),
              bot.engine.points_topic.empty() ? "(끔)" : bot.engine.points_topic.c_str(), bot.engine.points_min_height, bot.engine.points_max_height);
  std::printf("[multi_control_sim] noise: body[%s] camera[%s] lidar3d[%s]\n", noisy ? "on" : "off", camera.noise_summary().c_str(),
              bot.lidar3d ? lidar.noise_summary().c_str() : "없음");
  std::fflush(stdout);

  if (headless) {
    int signal = 0;
    sigwait(&stop_signals, &signal);
  } else {  // 진실 화면 + 오른쪽 패널 (카메라 color · depth, 조종 단추, 로봇마다의 패널) — recycling-ws 의 창과 같은 짜임
    std::vector<QWidget*> panels{new CameraPanel(camera, bot.camera_title), new DrivePanel(ui, bot.holonomic)};
    if (bot.panel) panels.push_back(bot.panel());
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
    window.setWindowTitle(QString::fromStdString("multi-control simulator — " + kind));
    window.setAttribute(Qt::WA_ShowWithoutActivating);  // 켜질 때 포커스를 가져가지 않는다 (recycling-ws 와 같다 — 터미널에 치던 키가 창으로 가지 않게)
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
  {
    std::lock_guard<std::mutex> lock(shot_mutex);
    lidar_stop = true;
  }
  shot_ready.notify_one();
  lidar_thread.join();
  app.shutdown();
  return 0;
}
