#include "items/shapes/cup_shape.hpp"

#include "items/shapes/crusher.hpp"
#include "items/shapes/shape_builder.hpp"

namespace openarm_recycling::data_make {

using srf_engine::Json;
using srf_simulator::lathe;
using srf_simulator::Surface;
using srf_simulator::Vec2f;
using srf_simulator::Vec3f;
using srf_simulator::wrapped_prism;

CupShape::CupShape(std::string kind, double crushed, const Json& values, const Json& crush, PrintSource& prints) : kind_(std::move(kind)), crushed_(crushed), values_(values), crush_(crush), prints_(prints) {}

Item CupShape::make(Dice& dice) const {
  const double low = dice.range(values_["diameter"]) / 2.0, high = low * dice.range(values_["taper"]), h = 2.0 * high * dice.range(values_["tall"]);
  const bool crushed = dice.chance(crushed_), printed = dice.chance(values_["printed"]);
  const Print print = prints_.next(dice);
  const double white = dice.range(0.75, 1.0);
  const std::array<double, 3> color{white, white, white * dice.range(0.9, 1.0)};
  Surface paper;
  paper.gloss = 0.3, paper.roughness = dice.range(0.4, 0.8);
  Surface outside = printed ? ShapeBuilder::surface(print) : paper;
  outside.metallic = 0.0;
  ShapeBuilder cup;
  cup.add("skin", wrapped_prism(low, high, h, 48, [](double, double) { return 1.0; }), 0.0, printed ? std::array<double, 3>{1.0, 1.0, 1.0} : color, outside);
  cup.add("inside", lathe(ShapeBuilder::fine({{high, h - 0.002}, {high + 0.0015, h - 0.002}, {high + 0.0015, h}, {high - 0.001, h}, {low - 0.001, 0.003}, {0.0, 0.003}}), 48), 0.0, color, paper);
  cup.add("foot", lathe({{0.0, 0.0}, {low, 0.0}}, 48), 0.0, color, paper);
  if (crushed) cup.warp(Crusher::crushed(crush_, h, dice));
  return cup.finish(kind_, "made_cup", crushed, false);
}

}  // namespace openarm_recycling::data_make
