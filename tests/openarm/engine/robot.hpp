#pragma once
// ROS 없이 도는 OpenArm: 장치 (openarm-srf) 위의 노드 전부. 진짜 팔과 시뮬레이터가 같은 것을 돌리고 장치만 다르다.
//   토픽 · 액션의 이름은 bridge 가 ROS 에서 받아 주는 것과 같다: 화면은 어느 쪽에 붙어도 같다
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "openarm_srf/openarm_device.hpp"
#include "srf_control/control_manager.hpp"
#include "srf_engine/context.hpp"
#include "srf_engine/node.hpp"
#include "srf_engine/util/json.hpp"

namespace openarm {

struct RobotOptions {
  std::string robot_description;                                 // URDF 본문
  std::string root_frame;                                        // 화면의 map 을 여기에 둔다
  std::map<std::string, std::vector<std::string>> controllers;  // 이름 → 관절
};
[[nodiscard]] RobotOptions robot_options(const srf_engine::Json& arms, std::string robot_description);  // configs/arms.yaml

class Robot {
 public:
  Robot(srf_engine::Context& context, openarm_srf::OpenArmDevice& device, const RobotOptions& options);
  ~Robot();
  void start();  // 제어 루프. 못 하면 std::runtime_error

 private:
  srf_control::ControlManager controls_;  // 노드보다 먼저: 노드가 갈 때 여기서 떨어진다
  std::vector<std::unique_ptr<srf_engine::Node>> nodes_;
};

}  // namespace openarm
