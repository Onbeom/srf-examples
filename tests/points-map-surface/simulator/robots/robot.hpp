#pragma once

// 시뮬레이터에 올리는 로봇 하나의 설정. 로봇마다 파일 하나 (turtlebot.cpp · turtlebot_manipulator.cpp · drone.cpp) 가 SimRobot 을 만들어 준다 —
// main.cpp 는 --robot 으로 고르기만 하고, 로봇마다 다른 것 (모델 · 하드웨어 대역 장치 · 센서 자리 · engine 설정 · 조종) 은 전부 여기에 담긴다.
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "engine/engine.hpp"
#include "srf_simulator/robots/robot_descriptions.hpp"
#include "lds03_srf/lds_device.hpp"
#include "opencr_srf/opencr_device.hpp"
#include "srf_engine/context.hpp"
#include "srf_engine/math.hpp"
#include "srf_engine/msgs.hpp"
#include "srf_engine/node.hpp"
#include "srf_engine/util/args.hpp"
#include "srf_simulator/robot.hpp"
#include "srf_simulator/world.hpp"

class QWidget;

struct SimRobot {
  srf_simulator::SimulatorRobot* robot = nullptr;            // 월드가 가진다
  // 하드웨어 대역 장치 (hardwares/): engine 에 넣으면 실기와 같은 드라이버 노드 (OpenCrNode · Lds03Node) 가 탄다. 없는 로봇은 비운다
  std::unique_ptr<opencr_srf::OpenCrDevice> opencr;          // 바퀴 · IMU · 팔
  std::unique_ptr<lds03_srf::LdsDevice> lidar;               // 2D 라이다
  std::vector<std::unique_ptr<srf_engine::Node>> drivers;    // 드라이버 라이브러리가 없는 장치의 자리 (드론의 비행 컨트롤러: cmd_vel 을 받고 odom · TF 를 낸다)
  points_map_surface::EngineOptions engine;                  // 이 로봇의 engine 설정 (모델 · 바퀴 · cartographer 입력). 지도 폴더 · 카메라 화각은 main 이 채운다
  // 관절값 (URDF 의 관절 이름 → 값): 로봇을 그릴 때 (render::RobotMesh) 쓴다 — 카메라 자리도 URDF 에서 나온다 (camera_rgb_optical_frame)
  std::function<std::map<std::string, double>()> joints;
  std::string camera_link = "camera_rgb_optical_frame";  // URDF 의 카메라 광학 프레임 (팔 달린 로봇 = 그리퍼 위 카메라)
  bool lidar3d = false;    // lidar_link (몸 위 7 cm) 에서 3D 라이다 → lidar/points
  bool holonomic = false;  // 옆걸음 · 오르내림도 된다 (조종 단추 · 키가 늘어난다)
  std::string camera_title;
  std::function<QWidget*()> panel;                                        // 창 오른쪽에 더할 이 로봇의 패널 (팔 슬라이더 등, panels/)
};

struct RobotArgs {
  srf_engine::Context& context;
  srf_simulator::World& world;
  srf_engine::msgs::Pose2D start;
  bool noisy;
  const srf_engine::Args& args;  // 로봇마다의 옵션 (--altitude …)
};

SimRobot make_turtlebot(const RobotArgs& a);              // 2D 라이다 + 몸 앞 카메라
SimRobot make_turtlebot_manipulator(const RobotArgs& a);  // 2D 라이다 + 팔, 그리퍼 위 카메라
SimRobot make_drone(const RobotArgs& a, bool lidar3d);    // 카메라 (30° 아래) [+ 3D 라이다]

// srf-simulator/data 의 URDF 본문 (xacro 의 이름 앞머리는 비운다)
// 이 앱의 몸 설명 (engine/description/points_map_surface_description — srf-simulator 가 주는 로봇 URDF 를 복사해 고친 것)
inline std::string read_app_urdf(const std::string& relative) {
  std::ifstream file(std::string(POINTS_MAP_SURFACE_DESCRIPTION_DIR) + "/points_map_surface_description/" + relative);
  std::stringstream text;
  text << file.rdbuf();
  return text.str();
}
