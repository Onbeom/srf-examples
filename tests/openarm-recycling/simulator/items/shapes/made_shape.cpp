#include "items/shapes/made_shape.hpp"

#include "items/shapes/crusher.hpp"
#include "items/shapes/gather.hpp"

namespace openarm_recycling {

Item MadeShape::make(Dice& dice) const {
  const bool crushed = dice.chance(values()["crushed"]);
  ShapeBuilder out;
  const bool rolls = build(out, dice);
  if (crushed) out.warp(Crusher::crushed(recipe_.crush, out.height(), dice));
  else if (dice.chance(values()["dented"])) out.warp(Crusher::dents(recipe_.crush, out.height(), dice));
  Dice folds = dice;  // 구겨도 무게는 그대로다
  const bool crumpled = values().contains("crumpled") && folds.chance(values()["crumpled"]);
  if (crumpled) out.warp(Gather(recipe_.crumple, out.narrow(), folds));
  auto item = out.finish(recipe_.kind, recipe_.name, crushed || crumpled, rolls && !crushed, dice.range(values()["mass"]));
  if (values().contains("limp")) item.config.limp = srf_simulator::LimpConfig{.stiffness = values()["limp"].as_double()};
  return item;
}

}  // namespace openarm_recycling
