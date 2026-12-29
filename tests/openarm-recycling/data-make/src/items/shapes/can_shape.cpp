#include "items/shapes/can_shape.hpp"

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

CanShape::CanShape(std::string kind, double crushed, const Json& values, const Json& crush, PrintSource& prints) : kind_(std::move(kind)), crushed_(crushed), values_(values), crush_(crush), prints_(prints) {}

Item CanShape::make(Dice& dice) const {
  double r = 0.0, h = 0.0;
  do r = dice.range(values_["diameter"]) / 2.0, h = dice.range(values_["height"]);
  while (ShapeBuilder::taken(values_, 2.0 * r, h));
  const auto& necks = values_["neck"].as_array();  // 좁아진 목의 반지름 / 몸통의 반지름. 구간 몇 개
  const double neck = r * dice.range(necks[dice.index(necks.size())]), rise = dice.range(values_["neck_height"]), foot = dice.range(values_["foot_height"]), curve = dice.range(0.6, 2.2);
  const double rim = dice.range(0.0015, 0.0035), deep = dice.range(0.002, 0.006), ribs = dice.chance(values_["ribs"]) ? dice.range(0.01, 0.03) : 0.0;
  const int count = 3 + static_cast<int>(dice.index(8));
  const bool bare = dice.chance(values_["bare"]), crushed = dice.chance(crushed_), dented = !crushed && dice.chance(values_["dented"]);
  const Print print = prints_.next(dice);
  const double shine = dice.range(0.15, 0.45), gray = dice.range(0.5, 0.95);
  const std::array<double, 3> metal{gray, gray, gray * dice.range(0.95, 1.03)}, lid = dice.chance(values_["colored_lid"]) ? dice.color(0.05, 0.9) : metal;
  const Surface body = bare ? ShapeBuilder::metal(shine) : ShapeBuilder::surface(print), aluminium = ShapeBuilder::metal(shine);
  Surface painted = aluminium;  // 그림의 바탕색이 목 · 바닥까지 이어진 캔
  painted.gloss = body.gloss, painted.roughness = body.roughness, painted.metallic = body.metallic;
  const bool neck_painted = !bare && dice.chance(values_["painted_neck"]), foot_painted = !bare && dice.chance(values_["painted_foot"]);

  ShapeBuilder can;
  const double top = h - rim - rise, side = top - foot;
  can.add("body", wrapped_prism(r, r, side, 48, crushed || dented || ribs > 0.0 ? [&](double, double t) { return 1.0 - ribs * std::pow(std::sin(3.14159265 * count * t), 2.0); } : std::function<double(double, double)>{}), foot, bare ? metal : std::array<double, 3>{1.0, 1.0, 1.0}, body);
  std::vector<Vec2f> shoulder;
  for (int i = 0; i <= 8; ++i) shoulder.push_back({r + (neck - r) * std::pow(i / 8.0, curve), top + rise * i / 8.0});
  can.add("neck", lathe(ShapeBuilder::fine(shoulder), 48), 0.0, neck_painted ? print.color : metal, neck_painted ? painted : aluminium);
  can.add("rim", lathe({{neck, h - rim}, {neck + 0.0008, h - rim * 0.5}, {neck, h}, {neck - 0.0015, h}, {neck - 0.0025, h - deep}}, 48), 0.0, metal, aluminium);
  can.add("lid", lathe(ShapeBuilder::fine({{neck - 0.0025, h - deep}, {neck * 0.8, h - deep}, {neck * 0.78, h - deep + 0.0008}, {0.0, h - deep + 0.0008}}), 48), 0.0, lid, aluminium);
  can.add("foot", lathe(ShapeBuilder::fine({{0.0, foot * 0.8}, {r * 0.55, foot * 0.5}, {r * 0.72, 0.0}, {r * 0.8, 0.0}, {r, foot}}), 48), 0.0, foot_painted ? print.color : metal, foot_painted ? painted : aluminium);

  const double turn = dice.angle(), plate = h - deep + 0.0012;
  const auto placed = [turn](double x, double wide, double tall) { return [=](Vec3f p) { return Vec3f{std::cos(turn) * (p[0] * wide + x) - std::sin(turn) * p[1] * tall, std::sin(turn) * (p[0] * wide + x) + std::cos(turn) * p[1] * tall, p[2]}; }; };
  if (dice.chance(values_["tab"])) can.add("tab", srf_simulator::warped(*lathe({{1.0, plate}, {1.0, plate + 0.001}, {0.35, plate + 0.001}, {0.35, plate}}, 20), placed(-neck * 0.12, neck * dice.range(0.35, 0.5), neck * dice.range(0.2, 0.32))), 0.0, dice.chance(0.2) ? dice.color(0.05, 0.9) : metal, aluminium);
  if (dice.chance(values_["open"])) can.add("hole", srf_simulator::warped(*lathe({{1.0, plate}, {0.0, plate}}, 20), placed(neck * 0.45, neck * 0.28, neck * 0.38)), 0.0, {0.02, 0.02, 0.02}, {});

  if (crushed) can.warp(Crusher::crushed(crush_, h, dice));
  else if (dented) can.warp(Crusher::dents(crush_, h, dice));
  return can.finish(kind_, "made_can", crushed, !crushed);
}

}  // namespace openarm_recycling::data_make
