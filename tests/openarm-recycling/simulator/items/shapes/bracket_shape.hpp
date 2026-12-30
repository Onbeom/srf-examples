#pragma once
// ㄱ 자로 꺾인 판: 쇠 브래킷 · 스티로폼 모서리 조각
#include "items/shapes/made_shape.hpp"

namespace openarm_recycling {

class BracketShape : public MadeShape {
 public:
  using MadeShape::MadeShape;

 private:
  bool build(ShapeBuilder& out, Dice& dice) const override;
};

}  // namespace openarm_recycling
