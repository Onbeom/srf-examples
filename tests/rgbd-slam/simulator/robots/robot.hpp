#pragma once

// 시뮬레이터에 올리는 "손에 든 RealSense" 하나의 설정 (robots/handheld.cpp 가 만든다): 몸 (srf_simulator::robots::Drone — 자유롭게 걷는 몸으로 쓴다) · URDF · engine 설정.
// 장치는 RealSense 뿐이라 main.cpp 가 대역 카메라를 engine 에 넣는다.
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <string>

#include "engine/engine.hpp"
#include "srf_engine/context.hpp"
#include "srf_engine/util/args.hpp"
#include "srf_simulator/robot.hpp"
#include "srf_simulator/world.hpp"

struct SimRobot {
  srf_simulator::SimulatorRobot* robot = nullptr;  // 월드가 가진다
  rgbd_slam::EngineOptions engine;                 // 모델 · 손 높이 (지도 폴더 · 카메라 화각은 main 이 채운다)
  std::function<std::map<std::string, double>()> joints;
  std::string camera_title;
};

struct RobotArgs {
  srf_engine::Context& context;
  srf_simulator::World& world;
  srf_engine::msgs::Pose2D start;
  bool noisy;
  const srf_engine::Args& args;
  double hold_height;  // 월드가 정한 손 높이
};

SimRobot make_handheld(const RobotArgs& a);

inline std::string read_text(const std::string& path) {
  std::ifstream file(path);
  std::stringstream text;
  text << file.rdbuf();
  return text.str();
}
