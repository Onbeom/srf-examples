#pragma once
// 시뮬레이터가 아는 물건의 자리 (카메라 없이): 벨트 위의 것만
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "engine/picking/item_source.hpp"
#include "items/line_item.hpp"
#include "srf_simulator/world.hpp"

namespace openarm_recycling {

class KnownItems : public ItemSource {
 public:
  explicit KnownItems(double belt_top) : belt_top_(belt_top) {}
  void update(const srf_simulator::World& world, const std::vector<LineItem>& items);  // 시뮬레이션 스레드에서 걸음마다
  [[nodiscard]] std::vector<BeltItem> items() const override;

 private:
  const double belt_top_;
  mutable std::mutex mutex_;
  std::vector<BeltItem> items_;
};

}  // namespace openarm_recycling
