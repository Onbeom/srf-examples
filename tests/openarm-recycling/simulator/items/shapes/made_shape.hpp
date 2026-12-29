#pragma once
// 지어낸 물건의 바탕: 모양은 물려받은 클래스가 쌓고, 찌그러뜨리기 · 무게 · 부딪히는 모양은 여기서 단다
#include "items/item_maker.hpp"
#include "items/shapes/recipe.hpp"
#include "items/shapes/shape_builder.hpp"

namespace openarm_recycling {

class MadeShape : public ItemMaker {
 public:
  explicit MadeShape(Recipe recipe) : recipe_(std::move(recipe)) {}
  [[nodiscard]] Item make(Dice& dice) const final;

 protected:
  virtual bool build(ShapeBuilder& out, Dice& dice) const = 0;  // 부품을 쌓는다. 돌려주는 것: 구르나
  [[nodiscard]] const srf_engine::Json& values() const { return recipe_.values; }
  [[nodiscard]] PrintSource& prints() const { return recipe_.prints; }

 private:
  Recipe recipe_;
};

}  // namespace openarm_recycling
