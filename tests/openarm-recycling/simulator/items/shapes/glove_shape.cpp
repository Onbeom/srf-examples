#include "items/shapes/glove_shape.hpp"

#include <cmath>

#include "items/shapes/look.hpp"
#include "items/shapes/wrinkles.hpp"

namespace openarm_recycling {

using srf_simulator::Vec2f;
using srf_simulator::Vec3f;

namespace {

// 눕힌 알약: (x, y) 에서 turn (rad, +y 에서) 쪽으로 뻗는다. 두께는 폭의 flat 배
ShapeBuilder::Mesh limb(double x, double y, double turn, double length, double r, double flat) {
  std::vector<Vec2f> profile;
  for (int i = 0; i <= 8; ++i) profile.push_back({r * std::sin(1.5708 * i / 8.0), r * (1.0 - std::cos(1.5708 * i / 8.0))});
  for (int i = 0; i <= 8; ++i) profile.push_back({r * std::cos(1.5708 * i / 8.0), length - r + r * std::sin(1.5708 * i / 8.0)});
  return srf_simulator::warped(*srf_simulator::lathe(ShapeBuilder::fine(profile), 24), [=](Vec3f p) { return Vec3f{x + std::cos(turn) * p[0] + std::sin(turn) * p[2], y - std::sin(turn) * p[0] + std::cos(turn) * p[2], p[1] * flat}; });
}

}  // namespace

bool GloveShape::build(ShapeBuilder& out, Dice& dice) const {
  const double size = dice.range(values()["size"]), flat = dice.range(0.2, 0.5), cuff = dice.range(0.05, 0.6), spread = dice.range(0.02, 0.2), wrinkle = dice.range(values()["wrinkle"]);
  const Coat coat = Look(values()["look"], prints()).next(dice);
  const auto add = [&](const std::string& name, double x, double y, double turn, double length, double r) { out.add(name, limb(size * x, size * y, turn, size * length, size * r, flat), 0.0, coat.color, coat.over(size)); };
  add("skin_palm", 0.0, -0.25 - cuff * 0.5, 0.0, 0.65 + cuff * 0.5, 0.23);
  for (int i = 0; i < 4; ++i) add("skin_" + std::to_string(i), -0.165 + 0.11 * i, 0.3, spread * (i - 1.5) + dice.range(-0.1, 0.1), (i == 1 || i == 2 ? 0.5 : 0.42) * dice.range(0.6, 1.0), 0.055);
  const double way = dice.chance(0.5) ? 1.0 : -1.0;
  add("skin_thumb", 0.14 * way, 0.02, way * dice.range(0.5, 1.1), 0.4, 0.06);
  const Wrinkles wrinkles(values()["folds"], dice);
  out.warp([&](Vec3f p) { return Vec3f{p[0], p[1], p[2] + wrinkle * wrinkles(p[0] / size * 2.0, p[1] / size * 2.0)}; });
  return false;
}

}  // namespace openarm_recycling
