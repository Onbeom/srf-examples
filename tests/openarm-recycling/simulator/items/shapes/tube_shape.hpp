#pragma once
// 곧은 막대와 관: 파이프 · 휴지심 · 빨대 · 나무젓가락 · 건전지
#include "items/shapes/made_shape.hpp"

namespace openarm_recycling {

class TubeShape : public MadeShape {
 public:
  using MadeShape::MadeShape;

 private:
  bool build(ShapeBuilder& out, Dice& dice) const override;
};

}  // namespace openarm_recycling
