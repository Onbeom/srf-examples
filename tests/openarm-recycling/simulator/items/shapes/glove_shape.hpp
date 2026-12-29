#pragma once
// 장갑: 손바닥과 다섯 손가락 (고무장갑 · 비닐장갑)
#include "items/shapes/made_shape.hpp"

namespace openarm_recycling {

class GloveShape : public MadeShape {
 public:
  using MadeShape::MadeShape;

 private:
  bool build(ShapeBuilder& out, Dice& dice) const override;
};

}  // namespace openarm_recycling
