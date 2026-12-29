#pragma once
// 지금 벨트 위에 무엇이 어디 있나
#include <vector>

#include "engine/picking/belt_item.hpp"

namespace openarm_recycling {

class ItemSource {
 public:
  virtual ~ItemSource() = default;
  [[nodiscard]] virtual std::vector<BeltItem> items() const = 0;  // 어느 스레드에서나
};

}  // namespace openarm_recycling
