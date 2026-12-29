#include "items/shapes/tube_shape.hpp"

#include <cmath>

#include "items/shapes/look.hpp"

namespace openarm_recycling {

using srf_simulator::lathe;
using srf_simulator::Vec3f;

bool TubeShape::build(ShapeBuilder& out, Dice& dice) const {
  double r = 0.0, h = 0.0;
  do r = dice.range(values()["diameter"]) / 2.0, h = dice.range(values()["height"]);
  while (ShapeBuilder::taken(values(), 2.0 * r, h));
  const int count = dice.count(values()["count"]);
  const bool hollow = values().contains("wall");  // 벽의 두께 / 반지름
  const double in = hollow ? r * (1.0 - dice.range(values()["wall"])) : 0.0, bend = dice.chance(values()["bend"]) ? dice.range(0.3, 1.6) : 0.0;
  const Coat coat = Look(values()["look"], prints()).next(dice), end = values().contains("ends") ? Look(values()["ends"], prints()).next(dice) : coat;
  for (int i = 0; i < count; ++i) {
    const double x = i * 2.3 * r, lean = i ? dice.range(-0.06, 0.12) : 0.0;
    const auto placed = [=](Vec3f p) {
      const double top = 0.72 * h, over = p[2] - top;
      if (bend > 0.0 && over > 0.0) p = {p[0] + std::sin(bend) * over, p[1], top + std::cos(bend) * over};
      return Vec3f{x + std::cos(lean) * p[0] + std::sin(lean) * p[2], p[1], std::cos(lean) * p[2] - std::sin(lean) * p[0]};
    };
    const std::string mine = std::to_string(i);
    out.add("skin_" + mine, srf_simulator::warped(*srf_simulator::wrapped_prism(r, r, h, 24, [](double, double) { return 1.0; }), placed), 0.0, coat.color, coat.surface);
    out.add("ends_" + mine, srf_simulator::warped(*lathe(ShapeBuilder::fine(hollow ? std::vector<srf_simulator::Vec2f>{{r, h}, {in, h}, {in, 0.0}, {r, 0.0}} : std::vector<srf_simulator::Vec2f>{{r, h}, {0.0, h}}), 24), placed), 0.0, end.color, end.surface);
    if (!hollow) out.add("foot_" + mine, srf_simulator::warped(*lathe({{0.0, 0.0}, {r, 0.0}}, 24), placed), 0.0, end.color, end.surface);
    if (dice.chance(values()["nub"])) out.add("nub_" + mine, lathe({{r * 0.35, h}, {r * 0.35, h + 0.0015}, {0.0, h + 0.0015}}, 24), 0.0, end.color, end.surface);
  }
  return count == 1 && bend == 0.0;
}

}  // namespace openarm_recycling
