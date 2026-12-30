#pragma once
#include "dice.hpp"
#include "prints/print.hpp"

namespace openarm_recycling {

class PrintSource {
 public:
  virtual ~PrintSource() = default;
  virtual Print next(Dice& dice) = 0;
  virtual Print page(Dice& dice) { return next(dice); }  // 글이 적힌 종이 (신문 · 전단 · 영수증 · 책)
};

}  // namespace openarm_recycling
