#pragma once
// ROS 2 의 OpenArm 을 srf 로: joint_states · tf · tf_static · robot_description 을 받기만 한다 (같은 이름의 토픽을 ROS 로 내지 않는다)
#include <string>

#include "ros2_bridge_srf/ros2_bridge.hpp"
#include "srf_engine/node.hpp"
#include "srf_engine/util/json.hpp"

namespace openarm {

struct EngineOptions {
  ros2_bridge_srf::Ros2BridgeOptions bridge;
  std::string root_frame;  // 비우면 map 을 두지 않는다
};

// configs/ros2.yaml → 옵션. domain_id 가 없으면 std::runtime_error (환경 변수를 따라 엉뚱한 로봇에 붙지 않게)
[[nodiscard]] EngineOptions engine_options(const srf_engine::Json& ros2);

class Engine {
 public:
  Engine(srf_engine::Context& context, const EngineOptions& options);
  ~Engine();
  Engine(const Engine&) = delete;
  Engine& operator=(const Engine&) = delete;

 private:
  srf_engine::Node node_;
  ros2_bridge_srf::Ros2Bridge bridge_;
};

}  // namespace openarm
