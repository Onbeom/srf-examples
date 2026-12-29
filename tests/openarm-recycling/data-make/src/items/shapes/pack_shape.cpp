#include "items/shapes/pack_shape.hpp"

#include <algorithm>

#include "items/shapes/crusher.hpp"
#include "items/shapes/shape_builder.hpp"

namespace openarm_recycling::data_make {

using srf_engine::Json;
using srf_simulator::lathe;
using srf_simulator::Surface;
using srf_simulator::Vec2f;
using srf_simulator::Vec3f;
using srf_simulator::wrapped_prism;

PackShape::PackShape(std::string kind, double crushed, const Json& values, const Json& crush, PrintSource& prints) : kind_(std::move(kind)), crushed_(crushed), values_(values), crush_(crush), prints_(prints) {}

Item PackShape::make(Dice& dice) const {
  double x = 0.0, z = 0.0;
  do x = dice.range(values_["width"]) / 2.0, z = 2.0 * x * dice.range(values_["tall"]);
  while (ShapeBuilder::taken(values_, 2.0 * x, z));
  const double y = x * dice.range(values_["depth"]);
  const bool crushed = dice.chance(crushed_);
  const Print print = prints_.next(dice);
  Surface card = ShapeBuilder::surface(print);
  card.size = 2.0 * std::max({x, y, z / 2.0}), card.metallic = 0.0;  // 그림 한 장이 가장 긴 변을 덮는다
  srf_simulator::Mesh box = *srf_simulator::grid_box(x, y, z / 2.0, 0.006);
  for (std::size_t i = 0; i < box.uvs.size(); ++i) if (box.normals[i][0] + box.normals[i][1] + box.normals[i][2] > 0.0F) box.uvs[i][1] = -box.uvs[i][1];  // 이 세 면은 그림이 거울에 비친다: 뒤집힌 글자로 종이팩을 알아보면 안 된다
  ShapeBuilder pack;
  pack.add("skin", std::make_shared<srf_simulator::Mesh>(std::move(box)), z / 2.0, {1.0, 1.0, 1.0}, card);
  if (crushed) pack.warp(Crusher::crushed(crush_, z, dice));
  return pack.finish(kind_, "made_pack", crushed, false);
}

}  // namespace openarm_recycling::data_make
