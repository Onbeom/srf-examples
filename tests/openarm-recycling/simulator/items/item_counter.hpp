#pragma once
// 물건마다 끝난 자리를 적고 센다: 어느 통에 들어갔나, 바닥에 떨어졌나
#include <string>
#include <vector>

#include "items/line_bin.hpp"
#include "items/line_item.hpp"
#include "srf_simulator/world.hpp"

namespace openarm_recycling {

class ItemCounter {
 public:
  explicit ItemCounter(std::vector<LineBin> bins);

  void update(const srf_simulator::World& world, std::vector<LineItem>& items) const;  // 시뮬레이션 스레드에서 걸음마다
  [[nodiscard]] std::string report(const std::vector<LineItem>& items) const;          // 종류마다 맞게 · 잘못 · 놓침과 자리의 표 (영어)

 private:
  std::vector<LineBin> bins_;
};

}  // namespace openarm_recycling
