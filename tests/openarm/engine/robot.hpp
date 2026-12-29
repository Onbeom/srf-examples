#pragma once
// ROS 없이 도는 OpenArm: 장치 (openarm-srf) 위의 노드 전부. 진짜 팔과 시뮬레이터가 같은 것을 돌리고 장치만 다르다.
//   팔로 가는 길은 하나다: 궤적 제어기의 목표. 받기 전에 한계 · 빠르기 · 충돌을 보고 (까닭과 함께 거절), 움직이는 내내 충돌을 다시 본다 (닿기 전에 장치가 스스로 선다: E-STOP 1)
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "engine/arm_check.hpp"
#include "openarm_srf/openarm_base_hardware.hpp"
#include "srf_engine/context.hpp"
#include "srf_engine/node.hpp"
#include "srf_engine/util/json.hpp"

namespace openarm {

struct RobotOptions {
  std::string robot_description;                                 // URDF 본문
  std::string root_frame;                                        // 화면의 map 을 여기에 둔다
  std::map<std::string, std::vector<std::string>> controllers;  // 이름 → 관절. 비우면 관절을 읽기만 한다
  bool activate = true;                                          // 노드 openarm 을 active 까지: 팔에 힘이 들어간다. false: 읽기까지만 (inactive), 사람이 켠다
};
[[nodiscard]] RobotOptions robot_options(const srf_engine::Json& arms, std::string robot_description);  // configs/arms.yaml

class Robot {
 public:
  Robot(srf_engine::Context& context, openarm_srf::OpenArmBaseHardware& device, const ArmCheck& check, const RobotOptions& options);  // device · check 가 이것보다 오래 산다
  ~Robot();
  void start();  // 제어 루프. 못 하면 std::runtime_error

 private:
  srf_engine::Context& context_;
  std::vector<std::unique_ptr<srf_engine::Node>> nodes_;
};

}  // namespace openarm
