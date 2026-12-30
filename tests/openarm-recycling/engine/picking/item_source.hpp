#pragma once
// 지금 벨트 위에 무엇이 어디 있나
#include <string>
#include <vector>

#include "engine/picking/belt_item.hpp"

namespace openarm_recycling {

class ItemSource {
 public:
  virtual ~ItemSource() = default;
  [[nodiscard]] virtual std::vector<BeltItem> items() const = 0;  // 어느 스레드에서나
  virtual void tried(const std::string& /*name*/) {}              // 팔이 이 물건을 집으려 했다: 옮겨졌을 수 있다
};

}  // namespace openarm_recycling
