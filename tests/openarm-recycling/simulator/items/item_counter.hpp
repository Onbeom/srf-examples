#pragma once
// 물건마다 끝난 자리를 적고 센다: 어느 통에 들어갔나, 바닥에 떨어졌나
#include <array>
#include <map>
#include <string>
#include <vector>

#include "items/line_item.hpp"
#include "srf_simulator/world.hpp"

namespace openarm_recycling {

class ItemCounter {
 public:
  explicit ItemCounter(const srf_engine::Json& line);  // configs/line.yaml 의 bins · bin_inside

  void update(const srf_simulator::World& world, std::vector<LineItem>& items) const;  // 시뮬레이션 스레드에서 걸음마다
  [[nodiscard]] std::string report(const std::vector<LineItem>& items) const;          // 종류 × 자리의 표 (영어)

 private:
  std::map<std::string, std::string> bins_;  // 통 → 담을 종류
  std::array<double, 3> inside_{};
};

}  // namespace openarm_recycling
