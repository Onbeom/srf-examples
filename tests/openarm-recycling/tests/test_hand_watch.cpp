// 손이 건드려 넘어진 것과 저절로 넘어진 것을 가려 센다
#include <cstdio>
#include <cstdlib>

#include "hand_watch.hpp"
#include "srf_engine/math.hpp"

using namespace openarm_recycling;

namespace {
BeltItem at(const char* name, double lean) {
  BeltItem item;
  item.name = name, item.center.rotation = srf_engine::math::from_axis_angle({1.0, 0.0, 0.0}, lean);
  return item;
}
}  // namespace

int main() {
  HandWatch watch;
  for (double t = 0.0; t < 6.0; t += 0.1) {
    const double down = t > 5.0 ? 1.57 : 0.0;
    watch.update(t, {at("pushed", down), at("alone", down), at("long_ago", down), at("lying", 1.57)}, t > 4.0 && t < 5.0 ? std::set<std::string>{"pushed", "lying"} : t < 1.0 ? std::set<std::string>{"long_ago"} : std::set<std::string>{});
  }
  if (watch.report() != "hands: touched 3 items before closing, 1 of them fell over (3 items fell over in all)\n") return std::fprintf(stderr, "failed: %s", watch.report().c_str()), 1;
  std::puts("ok");
}
