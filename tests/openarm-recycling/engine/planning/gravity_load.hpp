#pragma once
// 팔의 무게가 관절마다 거는 힘: URDF 의 질량을 사슬의 link 에 모아 (손 · 손가락은 마지막 link 에) 지금 자세에서 센다. 밑동은 똑바로 서 있다
#include <vector>

#include "srf_engine/msgs.hpp"
#include "srf_engine/urdf.hpp"
#include "srf_manipulation/arm_chain.hpp"

namespace openarm_recycling {

class GravityLoad {
 public:
  GravityLoad(const srf_engine::UrdfRobot& robot, const srf_manipulation::ArmChain& chain);
  [[nodiscard]] srf_manipulation::Joints torques(const srf_manipulation::ArmChain& chain, const srf_manipulation::Joints& q) const;  // N·m, 중력이 관절을 돌리는 쪽이 +

 private:
  struct Lump {
    double mass = 0.0;                    // kg
    srf_engine::msgs::Vector3 center{};  // m, 그 link 의 좌표로
  };
  std::vector<Lump> lumps_;  // chain.segments 의 차례
};

}  // namespace openarm_recycling
