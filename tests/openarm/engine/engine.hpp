#pragma once
// ROS 2 의 OpenArm 과 srf 사이
//   받기: joint_states · tf · tf_static · robot_description (같은 이름의 토픽을 ROS 로 내지 않는다)
//   알리기: diagnostics 의 "ros2" — joint_states 가 끊기면 ERROR
//   보내기 (commands: true 일 때만): 제어기마다 액션 <제어기>/follow_joint_trajectory. 보내기 바로 전에 ArmGuard 가 본다
#include <map>
#include <string>
#include <vector>

#include "engine/arm_guard.hpp"
#include "ros2_bridge_srf/ros2_bridge.hpp"
#include "srf_engine/node.hpp"
#include "srf_engine/util/json.hpp"

namespace openarm {

struct EngineOptions {
  ros2_bridge_srf::Ros2BridgeOptions bridge;
  std::string root_frame;  // 비우면 map 을 두지 않는다
  std::map<std::string, std::vector<std::string>> controllers;  // 명령을 받을 제어기 → 관절. 비면 받기만 한다
  ArmGuardOptions limits;
};

// configs/ros2.yaml → 옵션. domain_id 가 없거나 (환경 변수를 따라 엉뚱한 로봇에 붙지 않게) 한계가 0 보다 크지 않으면 std::runtime_error
[[nodiscard]] EngineOptions engine_options(const srf_engine::Json& ros2);

class Engine {
 public:
  Engine(srf_engine::Context& context, const EngineOptions& options);
  ~Engine();
  Engine(const Engine&) = delete;
  Engine& operator=(const Engine&) = delete;

 private:
  ros2_bridge_srf::Ros2BridgeOptions with_commands(const EngineOptions& options);

  void report_ros2();

  ArmGuard guard_;
  double joints_at_ = 0.0;  // ROS 에서 마지막 joint_states 가 온 때 (steady 초). 0 이면 아직. node_ 의 콜백만 만진다
  srf_engine::Node node_;
  ros2_bridge_srf::Ros2Bridge bridge_;
};

}  // namespace openarm
