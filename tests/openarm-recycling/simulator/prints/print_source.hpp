#pragma once
#include "dice.hpp"
#include "prints/print.hpp"

namespace openarm_recycling {

class PrintSource {
 public:
  virtual ~PrintSource() = default;
  virtual Print next(Dice& dice) = 0;
};

}  // namespace openarm_recycling
