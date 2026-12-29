#include "items/shapes/bracket_shape.hpp"

#include "items/shapes/look.hpp"

namespace openarm_recycling {

using srf_simulator::grid_box;
using srf_simulator::Vec3f;

bool BracketShape::build(ShapeBuilder& out, Dice& dice) const {
  const double wide = dice.range(values()["width"]), a = dice.range(values()["arm"]), b = dice.range(values()["arm"]), thick = dice.range(values()["thick"]);
  const Coat coat = Look(values()["look"], prints()).next(dice);
  const auto moved = [](const srf_simulator::Mesh& mesh, double y, double z) { return srf_simulator::warped(mesh, [=](Vec3f p) { return Vec3f{p[0], p[1] + y, p[2] + z}; }); };
  out.add("skin", moved(*grid_box(wide / 2.0, a / 2.0, thick / 2.0, 0.006), a / 2.0, thick / 2.0), 0.0, coat.color, coat.over(a));
  out.add("skin_up", moved(*grid_box(wide / 2.0, thick / 2.0, b / 2.0, 0.006), thick / 2.0, b / 2.0), 0.0, coat.color, coat.over(b));
  const double hole = wide * dice.range(0.1, 0.2);
  for (int i = 0, n = dice.count(values()["holes"]); i < n; ++i)
    for (const double z : {-0.0002, thick + 0.0002}) out.add("hole_" + std::to_string(i) + (z < 0.0 ? "_under" : ""), moved(*srf_simulator::lathe({{0.0, 0.0}, {hole, 0.0}}, 16), a * (i + 1.0) / (n + 0.6), z), 0.0, {0.03, 0.03, 0.03}, {});
  return false;
}

}  // namespace openarm_recycling
