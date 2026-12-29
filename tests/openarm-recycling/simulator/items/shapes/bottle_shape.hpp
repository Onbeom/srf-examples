#pragma once
// 병을 지어낸다: 페트병 · 세제통 · 샴푸통 · 요구르트병 · 유리병 · 스프레이캔. 몸 · 뚜껑의 겉은 설정의 look · cap
#include "items/shapes/made_shape.hpp"

namespace openarm_recycling {

class BottleShape : public MadeShape {
 public:
  using MadeShape::MadeShape;

 private:
  bool build(ShapeBuilder& out, Dice& dice) const override;
};

}  // namespace openarm_recycling
