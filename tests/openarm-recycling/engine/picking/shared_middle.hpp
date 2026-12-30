#pragma once
// 두 팔이 함께 닿는 로봇의 앞 가운데: 길마다 언제 어디에 있을지 적어 두고, 다른 팔이 적어 둔 것과 만나지 않는 길만 떠난다. 가운데 너머로는 어느 팔도 안 간다
//   한 팔이라도 가운데 밖에 있는 때에는 만날 수 없다: 두 팔의 지도 (own · whole) 가 그렇게 나뉜다. 둘 다 안에 있는 때만 몸으로 본다
//   길을 받는 제어기의 검사와 내내 지켜보는 검사는 이것과 따로 그대로 있다
#include <functional>
#include <map>
#include <mutex>

#include "engine/picking/arm_way.hpp"
#include "srf_engine/msgs.hpp"
#include "srf_manipulation/planning_scene.hpp"

namespace openarm_recycling {

class SharedMiddle {
 public:
  using Map = srf_manipulation::PlanningScene::Map;
  using Apart = std::function<bool(const srf_manipulation::Pose&)>;  // 두 팔의 관절이 이 자세일 때 서로 떨어져 있나
  // half: 가운데에서 양쪽으로 함께 쓰는 폭 (m). 0 이면 함께 쓰지 않는다: 두 팔은 저마다 제 반쪽에만 있다
  explicit SharedMiddle(double half) : half_(half) {}

  [[nodiscard]] double half() const { return half_; }
  // map 에서 팔이 못 가는 데를 막은 것. left: 왼팔인가
  [[nodiscard]] Map own(Map map, const srf_engine::msgs::Transform& world_from_robot, bool left) const { return walled(std::move(map), world_from_robot, left, half_ + kGap); }     // 가운데 밖만
  [[nodiscard]] Map whole(Map map, const srf_engine::msgs::Transform& world_from_robot, bool left) const { return walled(std::move(map), world_from_robot, left, kGap - half_); }  // 가운데까지

  // arm 이 now 부터 way 로 간다고 적는다. false: 다른 팔이 적어 둔 길과 만난다. 앞에 적은 것이 그대로 남는다
  [[nodiscard]] bool enter(const void* arm, ArmWay way, double now, const Apart& apart);
  void stand(const void* arm, ArmWay way);  // 이미 여기 서 있다: 묻지 않고 적는다

 private:
  static constexpr double kGap = 0.015, kFront = 0.14;  // m: 벽마다 더 비우는 폭, 이보다 앞에서만 (몸통은 가운데에 있다)
  static Map walled(Map map, const srf_engine::msgs::Transform& world_from_robot, bool left, double from);  // 제 쪽으로 from 보다 덜 간 데를 막는다

  const double half_;
  std::mutex mutex_;
  std::map<const void*, ArmWay> ways_;
};

}  // namespace openarm_recycling
