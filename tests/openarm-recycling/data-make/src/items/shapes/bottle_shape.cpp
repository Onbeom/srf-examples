#include "items/shapes/bottle_shape.hpp"

#include <algorithm>
#include <cmath>

#include "items/shapes/crusher.hpp"
#include "items/shapes/shape_builder.hpp"

namespace openarm_recycling::data_make {

using srf_engine::Json;
using srf_simulator::lathe;
using srf_simulator::Surface;
using srf_simulator::Vec2f;
using srf_simulator::Vec3f;
using srf_simulator::wrapped_prism;

namespace {

constexpr double kPi = 3.14159265358979;

}  // namespace

BottleShape::BottleShape(std::string kind, double crushed, const Json& values, const Json& crush, PrintSource& prints) : kind_(std::move(kind)), crushed_(crushed), values_(values), crush_(crush), prints_(prints) {}

Item BottleShape::make(Dice& dice) const {
  double r = 0.0, h = 0.0;
  do r = dice.range(values_["diameter"]) / 2.0, h = std::max(dice.range(values_["height"]), 3.2 * r);
  while (ShapeBuilder::taken(values_, 2.0 * r, h));
  const auto& necks = values_["neck"].as_array();  // 목의 반지름 / 몸통의 반지름. 구간 몇 개
  const double neck = std::max(0.011, r * dice.range(necks[dice.index(necks.size())])), shoulder = h * dice.range(values_["shoulder"]), rise = h * dice.range(0.06, 0.14), curve = dice.range(0.8, 3.0);
  const double waist = dice.chance(values_["waisted"]) ? dice.range(0.08, 0.25) : 0.0, waist_at = dice.range(0.3, 0.7), waist_wide = dice.range(0.08, 0.2);
  const double ribs = dice.chance(values_["ribs"]) ? dice.range(0.01, 0.035) : 0.0, rib = dice.range(0.008, 0.02);
  const double shape = dice.range(0.0, 1.0), square = shape < values_["square"].as_double() ? dice.range(3.0, 5.0) : 2.0;
  const int flutes = square == 2.0 && shape > 1.0 - values_["fluted"].as_double() ? 5 + static_cast<int>(dice.index(12)) : 0;
  const double flute = dice.range(0.015, 0.05);
  const auto body = [&](double z) {  // 높이 z 에서의 반지름
    const double t = (z / h - waist_at) / waist_wide;
    return r * (1.0 - waist * std::exp(-t * t)) * (1.0 - ribs * std::pow(std::sin(kPi * z / rib), 2.0));
  };
  std::vector<Vec2f> profile{{0.0, 0.006}, {r * 0.55, 0.004}, {r * 0.75, 0.0}, {r * 0.92, 0.002}};
  for (double z = 0.008; z < shoulder; z += 0.003) profile.push_back({body(z), z});
  const double from = body(shoulder), end = h - rise;
  for (int i = 0; i <= 16; ++i) profile.push_back({neck + (from - neck) * std::pow(1.0 - std::pow(i / 16.0, curve), 1.0 / curve), shoulder + (end - shoulder) * i / 16.0});
  profile.push_back({neck, h - 0.002});

  const bool crushed = dice.chance(crushed_), dented = !crushed && dice.chance(values_["dented"]);
  const Print print = prints_.next(dice);
  Surface clear;
  clear.gloss = 1.3, clear.roughness = dice.range(0.04, 0.2), clear.opacity = dice.range(values_["clear"]);
  const auto tint = dice.chance(values_["tinted"]) ? dice.color(0.1, 0.95) : dice.color(0.7, 0.95);

  ShapeBuilder bottle;
  bottle.add("shell", lathe(ShapeBuilder::fine(profile), 48), 0.0, tint, clear);
  if (!dice.chance(values_["bare"])) {
    const double low = std::max(0.01, shoulder * dice.range(0.05, 0.5)), high = std::min(shoulder, low + h * dice.range(values_["label"]));
    if (high - low > 0.012) bottle.add("label", wrapped_prism(1.0, 1.0, high - low, 48, [&](double, double t) { return body(low + t * (high - low)) + 0.0005; }), low, {1.0, 1.0, 1.0}, ShapeBuilder::surface(print));
  }
  // 몸은 네모나거나 골이 지고, 목으로 가며 둥글어진다
  if (square > 2.0 || flutes > 0) bottle.warp([&](Vec3f p) {
    const double a = std::atan2(p[1], p[0]), full = std::clamp((end - p[2]) / std::max(1e-6, end - shoulder), 0.0, 1.0);
    const double by = square > 2.0 ? std::pow(std::pow(std::abs(std::cos(a)), square) + std::pow(std::abs(std::sin(a)), square), -1.0 / square) : 1.0 - flute * std::pow(std::sin(flutes * a / 2.0), 2.0);
    const double k = 1.0 + (by - 1.0) * full;
    return Vec3f{p[0] * k, p[1] * k, p[2]};
  });
  if (dice.chance(values_["capped"])) {
    const double wide = neck + dice.range(0.0015, 0.004), tall = std::min(rise * 0.9, dice.range(0.01, 0.024));
    Surface plastic;
    plastic.gloss = 0.5, plastic.roughness = dice.range(0.3, 0.6);
    std::vector<Vec2f> cap{{wide, h - tall}, {wide, h - 0.001}, {wide - 0.001, h}, {0.0, h}};
    if (dice.chance(0.15)) cap = {{wide, h - tall}, {wide, h - 0.002}, {wide * 0.5, h}, {wide * 0.45, h + 0.014}, {0.0, h + 0.015}};  // 빨아 마시는 뚜껑
    bottle.add("cap", lathe(ShapeBuilder::fine(cap), 32), 0.0, dice.color(0.03, 0.95), plastic);
  }

  if (crushed) bottle.warp(Crusher::crushed(crush_, h, dice));
  else if (dented) bottle.warp(Crusher::dents(crush_, h, dice));
  return bottle.finish(kind_, "made_bottle", crushed, !crushed && square == 2.0);
}

}  // namespace openarm_recycling::data_make
