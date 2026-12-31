#pragma once
// 벨트의 흐름을 지켜본다: 막혀서 선 물건, 다른 물건과 맞닿아 흐른 물건
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "engine/picking/belt_item.hpp"
#include "srf_simulator/world.hpp"

namespace openarm_recycling {

class BeltWatch {
 public:
  using Pairs = std::vector<std::pair<std::string, std::string>>;
  explicit BeltWatch(double belt_speed) : slow_(0.2 * belt_speed) {}

  void update(double time, const std::vector<BeltItem>& items, const Pairs& touching);  // 시뮬레이션 스레드에서 걸음마다
  [[nodiscard]] std::string report() const;                                             // 영어
  [[nodiscard]] static Pairs touching(const srf_simulator::World& world, const std::vector<BeltItem>& items);

 private:
  static constexpr double kLong = 2.0;  // s: 이만큼 이어져야 센다. 떨어져 자리 잡는 동안은 아니다
  struct Seen {
    double x = 0.0, since = 0.0, low = 1e9;
    double stood = 0.0, beside = 0.0;  // s
    double at[2] = {0.0, 0.0};         // m: 마지막으로 선 자리 (x, y)
  };
  const double slow_;  // m/s: 이보다 느리면 막힌 것이다
  double last_ = 0.0;
  std::map<std::string, Seen> seen_;
};

}  // namespace openarm_recycling
