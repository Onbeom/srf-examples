#pragma once
// 자리에 오차가 있는 눈: 물건마다 늘 같은 쪽으로 by (m) 만큼 어긋나게 말한다. 진짜 카메라로 갈 때 팔이 얼마나 견디나 본다
#include <cmath>
#include <functional>

#include "engine/picking/item_source.hpp"

namespace openarm_recycling {

class ShiftedItems : public ItemSource {
 public:
  ShiftedItems(ItemSource& source, double by) : source_(source), by_(by) {}  // source 가 이것보다 오래 산다
  [[nodiscard]] std::vector<BeltItem> items() const override {
    auto out = source_.items();
    for (auto& item : out) {
      const double toward = static_cast<double>(std::hash<std::string>{}(item.name) % 360) * 3.14159265358979 / 180.0;
      item.center.translation.x += by_ * std::cos(toward), item.center.translation.y += by_ * std::sin(toward);
    }
    return out;
  }
  void tried(const std::string& name) override { source_.tried(name); }

 private:
  ItemSource& source_;
  const double by_;
};

}  // namespace openarm_recycling
