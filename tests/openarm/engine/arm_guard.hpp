#pragma once
// 팔 명령을 ROS 로 보내기 바로 전에 보는 문지기. ROS 의 궤적 제어기는 한계도 속도도 충돌도 보지 않는다.
// 진짜 하드웨어에는 아무것도 보내지 않는다: robot_description 의 ros2_control 이 모두 mock_components/GenericSystem 이어야 한다
// 여기서 보는 것: 관절 이름 · 숫자인가 · 관절 한계 · 지금 자세에서 이어지는가 · 속도. 충돌은 보지 않는다
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "srf_engine/msgs.hpp"
#include "srf_engine/msgs/control_msgs.hpp"

namespace openarm {

struct ArmGuardOptions {
  double max_rad_per_s = 1.0;     // 회전 관절
  double max_m_per_s = 0.1;       // 그리퍼 손가락
  double state_timeout = 1.0;     // 초: 이보다 오래된 joint_states 로는 보내지 않는다
};

class ArmGuard {
 public:
  explicit ArmGuard(ArmGuardOptions options) : options_(options) {}

  void set_description(const std::string& urdf);  // 못 읽으면 관절을 모르는 것으로 (모든 명령을 거절한다)
  void set_joints(const srf_engine::msgs::JointState& state, double now);

  // 보내도 되면 빈 글, 아니면 까닭 (영어). joints: 이 제어기의 관절들, now: set_joints 와 같은 시계의 초
  [[nodiscard]] std::string check(const srf_engine::msgs::control::FollowJointTrajectoryGoal& goal, const std::vector<std::string>& joints, double now) const;

 private:
  struct Joint {
    bool linear = false, limited = false;
    double lower = 0.0, upper = 0.0;
  };
  struct State {
    double position = 0.0, at = 0.0;
  };
  const ArmGuardOptions options_;
  mutable std::mutex mutex_;
  bool real_ = false;  // 가짜가 아닌 robot_description 을 한 번이라도 들었다: 진짜 팔이 같은 도메인에 있을 수 있어 다시 켤 때까지 거절한다
  std::map<std::string, Joint> joints_;
  std::map<std::string, State> states_;
};

}  // namespace openarm
