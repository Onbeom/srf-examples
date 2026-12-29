#include "items/item_shop.hpp"

#include <algorithm>
#include <stdexcept>

#include "items/file_items.hpp"
#include "items/shapes/bottle_shape.hpp"
#include "items/shapes/can_shape.hpp"
#include "items/shapes/cup_shape.hpp"
#include "items/shapes/pack_shape.hpp"
#include "prints/print_list.hpp"
#include "prints/print_maker.hpp"

namespace openarm_recycling::data_make {

using srf_engine::Json;

namespace {

std::unique_ptr<PrintSource> prints_of(const Json& prints, const std::string& file, const srf_simulator::Paths& paths, const std::filesystem::path& folder) {
  if (!prints.is_array()) return std::make_unique<PrintMaker>(prints, folder);
  std::vector<std::string> list;
  for (const auto& one : prints.as_array()) list.push_back(srf_engine::yaml::resolve_path(one.as_string(), file, paths));
  return std::make_unique<PrintList>(std::move(list));
}

std::unique_ptr<ItemMaker> shape_of(const std::string& name, const std::string& kind, double crushed, const Json& shapes, PrintSource& prints) {
  const Json& values = shapes[name];
  if (name == "can") return std::make_unique<CanShape>(kind, crushed, values, shapes["crush"], prints);
  if (name == "bottle") return std::make_unique<BottleShape>(kind, crushed, values, shapes["crush"], prints);
  if (name == "pack") return std::make_unique<PackShape>(kind, crushed, values, shapes["crush"], prints);
  if (name == "cup") return std::make_unique<CupShape>(kind, crushed, values, shapes["crush"], prints);
  throw std::runtime_error("items: no shape named " + name);
}

template <class List, class Share>
auto& pick(const List& list, Share share, Dice& dice) {
  double at = 0.0, total = 0.0;
  for (const auto& one : list) total += share(one);
  const double drawn = dice.range(0.0, total);
  const auto found = std::find_if(list.begin(), list.end(), [&](const auto& one) { return drawn < (at += share(one)); });
  if (found == list.end()) throw std::runtime_error("items: nothing has a share");
  return *found;
}

}  // namespace

ItemShop::ItemShop(const Json& items, const std::string& file, const srf_simulator::Paths& paths, const std::filesystem::path& folder) : prints_(prints_of(items["prints"], file, paths, folder)) {
  for (const auto& [name, values] : items["kinds"].as_object()) {
    Kind kind{values["share"].as_double(), {}};
    double made = 0.0;
    if (values.contains("made")) for (const auto& [shape, share] : values["made"].as_object()) {
      kind.makers.emplace_back(share.as_double(), shape_of(shape, name, values["crushed"].as_double(), items["shapes"], *prints_));
      made += share.as_double();
    }
    if (made < 1.0) kind.makers.emplace_back(1.0 - made, std::make_unique<FileItems>(name, values, *prints_, file, paths));
    kinds_.push_back(std::move(kind));
  }
}

Item ItemShop::make(Dice& dice) const {
  const Kind& kind = pick(kinds_, [](const Kind& one) { return one.share; }, dice);
  if (kind.makers.size() == 1) return kind.makers.front().second->make(dice);
  return pick(kind.makers, [](const auto& one) { return one.first; }, dice).second->make(dice);
}

}  // namespace openarm_recycling::data_make
