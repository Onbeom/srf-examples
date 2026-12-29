#pragma once
// 음료 캔을 지어낸다: 지름 · 높이 · 목 · 바닥 · 뚜껑 · 따개가 저마다 다르다
#include "items/shapes/made_shape.hpp"

namespace openarm_recycling {

class CanShape : public MadeShape {
 public:
  using MadeShape::MadeShape;

 private:
  bool build(ShapeBuilder& out, Dice& dice) const override;
};

}  // namespace openarm_recycling
