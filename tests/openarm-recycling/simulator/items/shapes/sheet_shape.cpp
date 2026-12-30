#include "items/shapes/sheet_shape.hpp"

#include <algorithm>
#include <cmath>

#include "items/shapes/look.hpp"
#include "items/shapes/wrinkles.hpp"

namespace openarm_recycling {

using srf_simulator::Vec3f;

namespace {
constexpr double kThin = 0.0004;  // m: 반 두께
}

bool SheetShape::build(ShapeBuilder& out, Dice& dice) const {
  const auto drawn = [&](const char* name) { return values().contains(name) ? dice.range(values()[name]) : 0.0; };
  const double wide = dice.range(values()["width"]), tall = wide * dice.range(values()["long"]), puff = drawn("puff"), wrinkle = drawn("wrinkle"), torn = drawn("torn"), curl = drawn("curl"), pitch = drawn("pitch"), bump = drawn("bump");
  const bool sealed = dice.chance(values()["sealed"]), pointed = dice.chance(values()["triangle"]), handles = dice.chance(values()["handles"]);
  const Wrinkles wrinkles(values()["folds"], dice), edge(values()["folds"], dice);
  const Coat coat = Look(values()["look"], prints()).next(dice);
  const double cell = std::max(wide, tall) / 56.0;
  srf_simulator::Mesh sheet = *srf_simulator::grid_box(wide / 2.0, tall / 2.0, kThin, pitch > 0.0 ? std::min(cell, pitch / 5.0) : cell);
  if (handles) {  // 손잡이 사이를 오려 낸다
    std::vector<std::uint32_t> kept;
    for (std::size_t i = 0; i < sheet.indices.size(); i += 3) {
      const auto& p = sheet.positions[sheet.indices[i]];
      if (std::abs(p[0]) > 0.24 * wide || p[1] < 0.24 * tall) kept.insert(kept.end(), sheet.indices.begin() + static_cast<std::ptrdiff_t>(i), sheet.indices.begin() + static_cast<std::ptrdiff_t>(i) + 3);
    }
    sheet.indices = std::move(kept);
  }
  out.add("skin", ShapeBuilder::faceted(*srf_simulator::warped(sheet, [&](Vec3f p) {
    const double u = 2.0 * p[0] / wide, v = 2.0 * p[1] / tall, side = p[2] / kThin, ends = std::clamp(((sealed ? 0.9 : 1.0) - std::abs(v)) / 0.4, 0.0, 1.0);
    double x = p[0] * (1.0 + torn * edge(u, v)), y = p[1] * (1.0 + torn * edge(v, u, 1.0));
    if (pointed) x *= 1.0 - 0.47 * (v + 1.0);
    double z = side * (kThin + 0.5 * puff * std::sqrt(std::max(0.0, 1.0 - u * u * u * u) * ends)) + wrinkle * wrinkles(u, v);
    if (pitch > 0.0) z += bump * std::pow(std::abs(std::sin(3.14159265 * p[0] / pitch) * std::sin(3.14159265 * p[1] / pitch)), 0.7) * (side > 0.0 || puff == 0.0 ? 1.0 : 0.0);
    if (sealed && std::abs(v) > 0.9) z += 0.0008 * std::sin(400.0 * p[1] * 3.14159265);  // 눌러 붙인 자리의 골
    if (curl > 0.01) {
      const double round = wide / curl, a = x / round;
      x = (round - z) * std::sin(a), z = round - (round - z) * std::cos(a);
    }
    return Vec3f{x, y, z};
  })), 0.0, coat.color, coat.over(std::max(wide, tall)));
  return false;
}

}  // namespace openarm_recycling
