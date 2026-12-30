#pragma once
// 위가 열린 그릇: 종이컵 · 투명 컵 · 배달 용기 · 요구르트 통 · 뚜껑 · 알루미늄 접시 · 스티로폼 받침 · 뚜껑 딴 통조림통
#include "items/shapes/made_shape.hpp"

namespace openarm_recycling {

class DishShape : public MadeShape {
 public:
  using MadeShape::MadeShape;

 private:
  bool build(ShapeBuilder& out, Dice& dice) const override;
};

}  // namespace openarm_recycling
