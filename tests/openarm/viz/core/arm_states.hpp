#pragma once
// App 마다 마지막 joint_states 와 robot_description 이 말하는 한계. 여러 App 이 팔의 값을 내도 섞지 않는다. 어느 스레드에서 불러도 된다
#include <cstdint>
#include <map>
#include <mutex>
#include <string>

#include "srf_engine/net/app_filter.hpp"
#include "srf_engine/node.hpp"
#include "srf_manipulation/self_collision.hpp"
#include "viz/core/joint_limits.hpp"

namespace openarm {

class ArmStates {
 public:
  struct State {
    srf_manipulation::Pose at;  // 관절 → 자리
    std::map<std::string, JointLimits> limits;
    std::uint64_t count = 0;  // joint_states 가 올 때마다 커진다. 0 = 아직 안 왔다
  };

  explicit ArmStates(srf_engine::Node& node);  // 이것이 사라지기 전에 node 를 끈다

  [[nodiscard]] State of(const srf_engine::net::AppFilter& app) const;  // 모두를 뜻하면 가장 최근에 온 것

 private:
  mutable std::mutex mutex_;
  std::map<std::string, State> states_;  // App 이름 →
  std::uint64_t count_ = 0;
};

}  // namespace openarm
