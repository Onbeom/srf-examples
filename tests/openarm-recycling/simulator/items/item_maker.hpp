#pragma once
#include "dice.hpp"
#include "items/item.hpp"

namespace openarm_recycling {

class ItemMaker {
 public:
  virtual ~ItemMaker() = default;
  [[nodiscard]] virtual Item make(Dice& dice) const = 0;
};

}  // namespace openarm_recycling
