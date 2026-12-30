#pragma once
// 손이 벨트 위의 물건을 잡기 앞에 건드리나, 그래서 넘어지나. 붙은 손가락이 벌어져 있는 동안의 접촉만 센다
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "engine/picking/belt_item.hpp"
#include "srf_simulator/world.hpp"

namespace openarm_recycling {

class HandWatch {
 public:
  void update(double time, const std::vector<BeltItem>& items, const std::set<std::string>& touched);  // touched: 벌린 손이 닿은 물건
  [[nodiscard]] std::string report() const;  // 한 줄 (영어)
  [[nodiscard]] static std::set<std::string> touched(const srf_simulator::World& world, const std::vector<BeltItem>& items);

 private:
  static constexpr double kSoon = 2.0;  // s: 건드린 뒤 이 안에 넘어지면 손 탓이다
  struct Seen {
    bool stood = false, touched = false, fell = false, pushed_over = false;
    double at = -1e9;  // 마지막으로 닿은 때
  };
  std::map<std::string, Seen> seen_;
};

}  // namespace openarm_recycling
