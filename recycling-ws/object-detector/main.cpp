// object-detector (PC 전용 — 로봇 Pi 4 에서는 무겁다): 로봇에 PeerNetwork 로 붙어, 로봇이 내는 토픽만으로
//   TSDF 3D 재구성 (ReconstructionNode — cuda → gpu → mps → cpu) 을 하고 바닥 위 물체의 3D 상자를 찾는다 (사용자 2026-12-15).
//   다음: 엔진의 object_detector (YOLO 종류 · shape_* 마커) 를 이리로 옮겨 3D 마커를 로봇에 보낸다.
//   창: 다시 만든 세계 (로봇 · 2D 지도 · 표면 · 지금 장 · 시야 · 물체 상자) — 진실과 견주면 시뮬 ↔ 실기 괴리다.
//   srf_recycling_ws_object_detector [--robot HOST:PORT] [--token TOKEN]
//     --robot 기본: 환경 변수 SRF_ROBOT, 없으면 127.0.0.1:9000 (srf 명령과 같다)
#include <QApplication>
#include <QLabel>
#include <QMainWindow>
#include <QStatusBar>
#include <QTimer>

#include <atomic>
#include <cmath>
#include <cstdint>
#include <csignal>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "object_detector_node.hpp"
#include "scene_view_node.hpp"
#include "srf_point_cloud_reconstruction/nodes/point_cloud_reconstruction_node.hpp"
#include "srf_engine/app.hpp"
#include "srf_engine/util/args.hpp"
#include "srf_engine/util/env.hpp"
#include "view/gpu_recycling_view.hpp"

#ifndef SRF_RECYCLING_WS_URDF_PATH
#define SRF_RECYCLING_WS_URDF_PATH "engine/description/turtlebot3_manipulation_description/urdf/turtlebot3_manipulation.urdf"
#endif
#ifndef SRF_RECYCLING_WS_CALIBRATION_DIR
#define SRF_RECYCLING_WS_CALIBRATION_DIR "artifacts/configs"
#endif

namespace {
std::atomic<bool> g_stop{false};
void request_stop(int) { g_stop.store(true); }
}  // namespace

int main(int argc, char** argv) {
  const srf_engine::Args args(argc, argv);
  if (args.help()) {
    std::cout << "usage: srf_recycling_ws_object_detector [--robot HOST:PORT] [--token TOKEN] [--sim] [--detect-url URL] [--port 9001]\n"
                 "  물체 검출 (object_detector — YOLO 종류 · shape_* 마커) 과 3D 재구성 (srf-point-cloud-reconstruction) 을 로봇 밖 PC 에서 한다\n"
                 "  --robot      로봇 (기본: SRF_ROBOT, 없으면 127.0.0.1:9000)\n"
                 "  --sim        로봇이 시뮬레이터다: 거르기 · 그리퍼 마스크를 sim_ 파일로, 검출을 실기에 맞춰 늦추고 버린다\n"
                 "               (SRF_SIM_DETECT_LATENCY 0.55 s · SRF_SIM_DETECT_DROP 0.30 · SRF_SIM_DETECT_FLIP 0.08)\n"
                 "  --detect-url 검출기 서버 (기본: SRF_RECYCLING_WS_DETECT_URL, 없으면 http://127.0.0.1:8768/detect)\n"
                 "  --port       이 프로그램도 다른 프로그램을 받는다 (기본 0 = 안 받음 — 로봇에만 붙는다)\n";
    return 0;
  }
  const std::string robot = args.get("--robot", srf_engine::env::get("SRF_ROBOT", "127.0.0.1:9000"));
  const std::string token = args.get("--token", srf_engine::env::get("SRF_TOKEN", ""));
  const bool sim = args.flag("--sim");
  const std::string detect_url = args.get("--detect-url", srf_engine::env::get("SRF_RECYCLING_WS_DETECT_URL", "http://127.0.0.1:8768/detect"));
  const int port = args.get("--port", 0);
  for (const auto& list : {args.unknown(), args.positional()}) {
    if (!list.empty()) {
      std::cerr << "알 수 없는 인자: " << list.front() << " (--help)\n";
      return 2;
    }
  }
  std::signal(SIGINT, request_stop);
  std::signal(SIGTERM, request_stop);

  QApplication application(argc, argv);
  // App: 로봇 (server) 주소로 붙는다. 재구성 (라이브러리) 이 3D 마커 · 표면을 내고, 장면 노드가 그걸 받아 창에 그린다
  srf_engine::net::PeerNetworkOptions network;
  network.name = "srf_recycling_ws_object_detector";
  network.servers = {robot};  // 끊기면 1초마다 다시 붙는다
  network.token = token;
  if (port > 0) {
    network.host = "0.0.0.0";
    network.port = static_cast<std::uint16_t>(port);
  }
  // 물체 검출기: 엔진에 있던 것 그대로 (사용자 2026-12-15 — 로봇에서 PC 로). 로봇의 가공 깊이 (depth_processor) 를 받는다
  srf_recycling_ws::ObjectDetectorNode::Options detector;
  detector.detect_url = detect_url;
  const std::filesystem::path calibration = srf_engine::env::get("SRF_RECYCLING_WS_CALIBRATION_DIR", SRF_RECYCLING_WS_CALIBRATION_DIR);
  detector.ignore_path_realsense = (calibration / (sim ? "detector/sim_realsense_ignore.json" : "detector/real_realsense_ignore.json")).string();
  detector.gripper_mask_path = (calibration / (sim ? "detector/sim_realsense_gripper_ignore_mask.json" : "detector/real_realsense_gripper_ignore_mask.json")).string();
  detector.depth_topic = "camera/depth/image_rect_raw/process";  // depth_processor 출력 (컬러 크기 · 컬러 화각, 고친 카메라 프레임)
  detector.camera_frame = detector.depth_frame = "camera_color_optical_frame_fitted";
  {  // 받는 쪽 카메라 모델: 깊이 화각 = 컬러 화각 (가공 깊이는 컬러에 맞췄다), 세로는 16:9 에서 — 엔진 (미션) 과 같은 식
    const double hfov = 70.36, vfov = 2.0 * std::atan(std::tan(hfov * 3.14159265358979323846 / 360.0) * 9.0 / 16.0) * 360.0 / (2.0 * 3.14159265358979323846);
    detector.camera = srf_recycling_ws::detector::CameraModel{hfov, hfov, vfov};
  }
  if (sim) {  // 시뮬레이터 렌더 + 가까운 검출기는 실기보다 빠르고 잘 본다 → 실기 검출에 맞춘다 (2026-12-08 실기 lock on 비교)
    detector.min_latency = std::stod(srf_engine::env::get("SRF_SIM_DETECT_LATENCY", "0.55"));
    detector.item_drop_rate = std::stod(srf_engine::env::get("SRF_SIM_DETECT_DROP", "0.30"));
    detector.item_flip_rate = std::stod(srf_engine::env::get("SRF_SIM_DETECT_FLIP", "0.08"));
  }
  srf_recycling_ws::sim::SceneViewNode* node_ptr = nullptr;
  srf_point_cloud_reconstruction::PointCloudReconstructionNode* reconstruction_ptr = nullptr;
  srf_engine::App app(
      [&node_ptr, &reconstruction_ptr, &detector](srf_engine::Context& context) {
        std::vector<std::unique_ptr<srf_engine::Node>> nodes;
        // 자기 몸 거르기: robot_description 의 package:// 메시를 이 PC 의 description 폴더에서 찾는다 (<description>/<패키지>/…)
        auto reconstruction = std::make_unique<srf_point_cloud_reconstruction::PointCloudReconstructionNode>(
            context, "point_cloud_reconstruction",
            std::map<std::string, srf_engine::ParamValue>{
                {"package_path", std::filesystem::path(SRF_RECYCLING_WS_URDF_PATH).parent_path().parent_path().parent_path().string()}});
        reconstruction_ptr = reconstruction.get();
        nodes.push_back(std::move(reconstruction));
        // package:// 메시는 이 PC 의 description 에서 찾는다 (ROS 의 RViz 처럼 — robot_description 에는 경로만 온다)
        auto node = std::make_unique<srf_recycling_ws::sim::SceneViewNode>(
            context, std::filesystem::path(SRF_RECYCLING_WS_URDF_PATH).parent_path().string());
        node_ptr = node.get();
        nodes.push_back(std::move(node));
        nodes.push_back(std::make_unique<srf_recycling_ws::ObjectDetectorNode>(context, detector));
        return nodes;
      },
      network);
  auto& node = *node_ptr;
  auto& reconstruction = *reconstruction_ptr;

  QMainWindow window;
  window.setWindowTitle(QString("object-detector — 로봇 %1 이 본 세계 (TSDF · 물체)").arg(QString::fromStdString(robot)));
  // 시뮬레이터 진실 화면과 같은 뷰 · 같은 조작 (드래그 회전 · 오른쪽 드래그 이동 · 휠 · F 따라가기 · L 라이다 · W/A/S/D 주행)
  window.setCentralWidget(srf_recycling_ws::sim::make_scene_view(node.scene(), node.snapshots(), node, "cmd_vel_teleop", &window));
  auto* status = new QLabel;
  window.statusBar()->addWidget(status);
  QTimer status_timer;
  QObject::connect(&status_timer, &QTimer::timeout, status, [&node, &reconstruction, status, &application] {
    if (g_stop.load()) application.quit();
    const auto s = node.stats();
    const auto r = reconstruction.stats();
    const auto mark = [](bool on) { return on ? "O" : "-"; };
    status->setText(QString("robot_description %1 · map %2 · 위치 (map→base_footprint) %3 · TSDF [%4] 블록 %5 · 표면 %6 · 물체 %7 · 쌓은 클라우드 %8")
                        .arg(mark(s.robot), mark(s.map), mark(s.pose))
                        .arg(QString::fromStdString(r.device.empty() ? "-" : r.device))
                        .arg(static_cast<qulonglong>(r.blocks))
                        .arg(static_cast<qulonglong>(r.surface))
                        .arg(static_cast<qulonglong>(r.objects))
                        .arg(static_cast<qulonglong>(r.clouds)));
  });
  status_timer.start(250);
  window.resize(1100, 760);
  window.show();
  std::printf("[object-detector] 로봇 %s 에 붙는다. Ctrl+C 또는 창을 닫으면 끝난다.\n", robot.c_str());
  std::fflush(stdout);
  const int code = application.exec();
  app.shutdown();
  return code;
}
