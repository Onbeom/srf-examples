// 막힌 물건과 맞닿은 물건을 센다: 흐르는 것 · 선 것 · 손에 들린 것
#include <cstdio>
#include <cstdlib>

#include "items/belt_watch.hpp"

using namespace openarm_recycling;

namespace {
void check(bool ok, const char* what) {
  if (!ok) std::fprintf(stderr, "failed: %s\n", what), std::exit(1);
}

BeltItem at(const char* name, double x, double z) {
  BeltItem item;
  item.name = name, item.center.translation = {x, 0.0, z};
  return item;
}
}  // namespace

int main() {
  BeltWatch watch(0.1);
  for (double t = 0.0; t < 9.0; t += 0.01) {
    const bool touch = t < 3.0;
    watch.update(t, {at("flows", 0.1 * t, 0.9), at("rolls", 0.05 * t, 0.9), at("jams", 0.1 * std::min(t, 2.0), 0.9), at("held", 0.3, t < 1.0 ? 0.9 : 1.1)}, touch ? BeltWatch::Pairs{{"flows", "rolls"}} : BeltWatch::Pairs{});
  }
  check(watch.report() == "belt: 4 items, stood still 1 (longest 6 s, jams at x 0.20 y 0.00), against another item 2\n", watch.report().c_str());
  std::puts("ok");
}
