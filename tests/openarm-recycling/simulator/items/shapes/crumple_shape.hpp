#pragma once
// 구겨 뭉친 것: 호일 · 종이 · 비닐봉투 (묶은 것은 꼭지가 있다) · 양파망 · 천
#include "items/shapes/made_shape.hpp"

namespace openarm_recycling {

class CrumpleShape : public MadeShape {
 public:
  using MadeShape::MadeShape;

 private:
  bool build(ShapeBuilder& out, Dice& dice) const override;
};

}  // namespace openarm_recycling
