#pragma once
// 두 팔이 함께 닿는 로봇의 앞 가운데: 한 번에 한 팔만 빌린다. 안 빌린 팔은 그 밖에서만 움직이고, 빌린 팔도 그 너머로는 안 간다
//   돌려주는 것은 밖에 서 있는 것을 본 뒤에 빌린 팔이 스스로 한다. 멈춘 팔 (E-STOP …) 은 돌려주지 않는다: 팔이 아직 거기 있다
#include <atomic>

#include "srf_engine/msgs.hpp"
#include "srf_manipulation/planning_scene.hpp"

namespace openarm_recycling {

class SharedMiddle {
 public:
  using Map = srf_manipulation::PlanningScene::Map;
  // half: 가운데에서 양쪽으로 함께 쓰는 폭 (m). 0 이면 빌려주지 않는다: 두 팔은 저마다 제 반쪽에만 있다
  explicit SharedMiddle(double half) : half_(half) {}

  [[nodiscard]] double half() const { return half_; }
  // map 에서 팔이 못 가는 데를 막은 것. left: 왼팔인가
  [[nodiscard]] Map own(Map map, const srf_engine::msgs::Transform& world_from_robot, bool left) const { return walled(std::move(map), world_from_robot, left, half_ + kGap); }     // 안 빌린 팔
  [[nodiscard]] Map whole(Map map, const srf_engine::msgs::Transform& world_from_robot, bool left) const { return walled(std::move(map), world_from_robot, left, kGap - half_); }  // 빌린 팔

  [[nodiscard]] bool free() const { return half_ > 0.0 && holder_ == nullptr; }
  [[nodiscard]] bool held_by(const void* arm) const { return holder_ == arm; }
  bool borrow(const void* arm) {
    const void* nobody = nullptr;
    return half_ > 0.0 && holder_.compare_exchange_strong(nobody, arm);
  }
  void give_back(const void* arm) { holder_.compare_exchange_strong(arm, nullptr); }  // 빌리지 않은 팔이 부르면 아무 일도 없다

 private:
  static constexpr double kGap = 0.015, kFront = 0.14;  // m: 벽마다 더 비우는 폭, 이보다 앞에서만 (몸통은 가운데에 있다)
  static Map walled(Map map, const srf_engine::msgs::Transform& world_from_robot, bool left, double from);  // 제 쪽으로 from 보다 덜 간 데를 막는다

  const double half_;
  std::atomic<const void*> holder_ = nullptr;
};

}  // namespace openarm_recycling
