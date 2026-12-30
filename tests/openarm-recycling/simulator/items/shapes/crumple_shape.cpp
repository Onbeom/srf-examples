#include "items/shapes/crumple_shape.hpp"

#include <algorithm>
#include <cmath>

#include "items/shapes/look.hpp"
#include "items/shapes/wrinkles.hpp"

namespace openarm_recycling {

using srf_simulator::Vec2f;
using srf_simulator::Vec3f;

bool CrumpleShape::build(ShapeBuilder& out, Dice& dice) const {
  const double r = dice.range(values()["size"]) / 2.0, flat = dice.range(values()["flat"]), along = dice.range(values()["long"]), deep = dice.range(values()["depth"]);
  const double knot = dice.chance(values()["knot"]) ? dice.range(0.5, 1.1) : 0.0;
  const Wrinkles wrinkles(values()["folds"], dice);
  const Coat coat = Look(values()["look"], prints()).next(dice);
  std::vector<Vec2f> half;
  for (int i = 0; i <= 72; ++i) half.push_back({r * std::sin(3.14159265 * i / 72.0), -r * std::cos(3.14159265 * i / 72.0)});
  out.add("skin", ShapeBuilder::faceted(*srf_simulator::warped(*srf_simulator::lathe(half, 108), [&](Vec3f p) {
    const double x = p[0] / r, y = p[1] / r, z = p[2] / r, k = 1.0 + deep * wrinkles(x, y, z), tuft = std::clamp((z - 0.8) / 0.2, 0.0, 1.0);
    const double wide = k * (1.0 - 0.5 * std::sin(3.14159265 * tuft)) + knot * 0.35 * tuft;
    return Vec3f{p[0] * (knot > 0.0 ? wide : k) * along, p[1] * (knot > 0.0 ? wide : k), std::max(p[2] * k, -0.7 * r) * flat + knot * r * tuft};
  })), 0.0, coat.color, coat.over(3.0 * r));
  return false;
}

}  // namespace openarm_recycling
