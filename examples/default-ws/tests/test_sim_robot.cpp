#include <array>
#include <vector>

#include "robot/waffle_pi_arm.hpp"

#include "test_framework.hpp"

namespace {

// actual = 장착 자리 (ArmMount) 가 주는 팔 상태의 위치 (관절 다섯)
void check_arm(const std::array<double, 5>& expected,
               const std::vector<double>& actual, double tolerance) {
  CHECK_EQ(expected.size(), actual.size());
  for (std::size_t index = 0; index < expected.size() && index < actual.size(); ++index) {
    CHECK_NEAR(expected[index], actual[index], tolerance);
  }
}

}  // namespace

SRF_TEST(waffle_pi_arm_manual_stow_reaches_target) {
  srf_default_ws::sim::WafflePiArm robot(false, 7);
  robot.set_manual_arm(true);
  robot.set_arm_target(srf_default_ws::sim::WafflePiArm::kStow);
  for (int step = 0; step < 200; ++step) {
    robot.tick(static_cast<double>(step) * 0.01, 0.01);
  }
  check_arm(srf_default_ws::sim::WafflePiArm::kStow, robot.arm_state().position, 1e-3);

  const auto state = robot.state();
  CHECK_NEAR(srf_default_ws::sim::WafflePiArm::kStow[0], state.joints.at("joint1"), 1e-3);
  CHECK_NEAR(srf_default_ws::sim::WafflePiArm::kStow[3], state.joints.at("joint4"), 1e-3);
  CHECK_NEAR(srf_default_ws::sim::WafflePiArm::kStow[4], state.joints.at("gripper_left_joint"), 1e-3);
}

SRF_TEST(waffle_pi_arm_controller_target_when_manual_off) {
  srf_default_ws::sim::WafflePiArm robot(false, 11);
  robot.set_manual_arm(false);
  robot.set_controller_arm_target(srf_default_ws::sim::WafflePiArm::kHome);
  robot.tick(0.01, 0.01);
  check_arm(srf_default_ws::sim::WafflePiArm::kHome, robot.arm_state().position, 1e-9);

  robot.set_manual_arm(true);
  robot.set_arm_target(srf_default_ws::sim::WafflePiArm::kStow);
  for (int step = 0; step < 200; ++step) {
    robot.tick(0.02 + static_cast<double>(step) * 0.01, 0.01);
  }
  check_arm(srf_default_ws::sim::WafflePiArm::kStow, robot.arm_state().position, 1e-3);
}
