#include "items/shapes/look.hpp"

#include "items/shapes/shape_builder.hpp"

namespace openarm_recycling {

Coat Look::next(Dice& dice) const {
  const auto drawn = [&](const char* name, double low, double high) { return values_.contains(name) ? dice.range(values_[name]) : dice.range(low, high); };
  Coat coat;
  const bool page = dice.chance(values_["page"]);
  if (page || dice.chance(values_["printed"])) {
    coat.surface = ShapeBuilder::surface(page ? prints_.page(dice) : prints_.next(dice)), coat.printed = true;
    coat.surface.metallic = 0.0;
  } else {
    if (values_.contains("colors")) {
      const auto& all = values_["colors"].as_array();
      const auto& one = all[dice.index(all.size())].as_array();
      const double shade = 1.0 - drawn("vary", 0.0, 0.15);
      for (std::size_t k = 0; k < 3; ++k) coat.color[k] = one.at(k).as_double() * shade * dice.range(0.95, 1.0);
    } else {
      coat.color = dice.color(0.04, 0.96);
    }
    if (values_.contains("textures")) coat.surface.texture = dice.pick(values_["textures"]), coat.surface.size = values_["texture_size"].as_double();
    coat.surface.metallic = 0.0;
  }
  coat.surface.gloss = drawn("gloss", 0.3, 0.8), coat.surface.roughness = drawn("roughness", 0.3, 0.6);
  if (values_.contains("metallic")) coat.surface.metallic = dice.range(values_["metallic"]);
  if (values_.contains("opacity") && !coat.printed) coat.surface.opacity = dice.range(values_["opacity"]);
  return coat;
}

}  // namespace openarm_recycling
