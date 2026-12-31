// 넓은 물건을 난간 사이에: 길게 돌리고, 안쪽으로 당기고, 그래도 넓으면 안 내보낸다
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "items/item_placement.hpp"

using namespace openarm_recycling;

namespace {
void check(bool ok, const char* what) {
  if (!ok) std::fprintf(stderr, "failed: %s\n", what), std::exit(1);
}

Item box(double a, double b, double height) {
  Item item;
  item.height = height, item.radius = std::max(a, b);
  auto& part = item.config.parts.emplace_back("body", srf_simulator::SolidPart{}).second;
  part.shape = srf_simulator::SolidShape::Box, part.a = a, part.b = b, part.height = height, part.collides = true;
  return item;
}
}  // namespace

int main() {
  constexpr double kHalf = 0.17;
  ItemPlacement placement;
  double y = 0.1;
  const auto bag = box(0.10, 0.20, 0.02);
  check(std::abs(placement.across(bag) - 0.40) < 1e-6, "the width across the belt is the item's own");
  check(placement.fit(bag, kHalf, y) && placement.across(bag) < 0.21 && y < 0.071, "a wide bag turns along the belt and lies between the rails");
  placement = {}, y = 0.1;
  check(placement.fit(box(0.05, 0.12, 0.02), kHalf, y) && placement.yaw == 0.0 && std::abs(y - 0.05) < 1e-6, "a flat item does not lie on a rail");
  placement = {}, y = 0.1;
  check(placement.fit(box(0.12, 0.12, 0.3), kHalf, y) && placement.yaw == 0.0 && y == 0.1, "other items stay where the dice put them");
  check(!placement.fit(box(0.2, 0.2, 0.02), kHalf, y), "an item wider than the belt in every way is not fed");
  std::puts("ok");
}
