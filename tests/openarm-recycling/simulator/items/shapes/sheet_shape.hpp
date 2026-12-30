#pragma once
// 얇은 것: 펼친 봉투 · 과자 봉지 (부푼 것) · 포장 비닐 · 에어캡 · 계란판 (올록볼록) · 전단 · 영수증 (말린 것) · 천
#include "items/shapes/made_shape.hpp"

namespace openarm_recycling {

class SheetShape : public MadeShape {
 public:
  using MadeShape::MadeShape;

 private:
  bool build(ShapeBuilder& out, Dice& dice) const override;
};

}  // namespace openarm_recycling
