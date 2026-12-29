#include "items/shapes/pack_shape.hpp"

#include <algorithm>

#include "items/shapes/look.hpp"

namespace openarm_recycling {

using srf_simulator::Vec3f;

bool PackShape::build(ShapeBuilder& pack, Dice& dice) const {
  double x = 0.0, z = 0.0;
  do x = dice.range(values()["width"]) / 2.0, z = 2.0 * x * dice.range(values()["tall"]);
  while (ShapeBuilder::taken(values(), 2.0 * x, z));
  const double y = x * dice.range(values()["depth"]);
  const Coat coat = Look(values()["look"], prints()).next(dice);
  srf_simulator::Mesh box = *srf_simulator::grid_box(x, y, z / 2.0, 0.006);
  for (std::size_t i = 0; i < box.uvs.size(); ++i) if (box.normals[i][0] + box.normals[i][1] + box.normals[i][2] > 0.0F) box.uvs[i][1] = -box.uvs[i][1];  // 이 세 면은 그림이 거울에 비친다: 뒤집힌 글자로 종이팩을 알아보면 안 된다
  pack.add("skin", std::make_shared<srf_simulator::Mesh>(std::move(box)), z / 2.0, coat.color, coat.over(2.0 * std::max({x, y, z / 2.0})));
  if (dice.chance(values()["gable"])) {  // 우유팩의 지붕: 위가 한 줄로 모인다
    const double eave = z * dice.range(0.7, 0.82), ridge = z * 0.93;
    pack.warp([=](Vec3f p) { return Vec3f{p[0], p[1] * (1.0 - 0.96 * std::clamp((p[2] - eave) / (ridge - eave), 0.0, 1.0)), p[2]}; });
  }
  return false;
}

}  // namespace openarm_recycling
