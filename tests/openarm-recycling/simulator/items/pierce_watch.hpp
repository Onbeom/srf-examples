#pragma once
// 손끝이 무른 것을 뚫고 들었나. 진짜 비닐에는 구멍이 없다: 시뮬레이터의 조각 사이로 손끝이 빠져 들린 것을 가려낸다
#include <array>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "items/line_item.hpp"
#include "srf_simulator/world.hpp"

namespace openarm_recycling {

class PierceWatch {
 public:
  explicit PierceWatch(double belt_top) : belt_top_(belt_top) {}
  void update(const srf_simulator::World& world, std::vector<LineItem>& items);  // 시뮬레이션 스레드에서 걸음마다. LineItem::pierced 를 적는다

 private:
  using Core = std::pair<std::array<double, 3>, std::array<double, 3>>;
  static constexpr double kEvery = 0.1, kLong = 0.2;  // s: 보는 사이 · 이만큼 이어져야 뚫은 것이다 (흔들리다 스친 것은 아니다)

  const double belt_top_;
  double next_ = 0.0;
  std::map<int, Core> cores_;            // 손가락의 몸 → 그 심 (몸 기준): 손끝 1 cm 위에서 6 cm 위까지
  std::map<std::string, double> since_;  // 뚫린 채 들려 있는 것 → 처음 본 때
};

}  // namespace openarm_recycling
