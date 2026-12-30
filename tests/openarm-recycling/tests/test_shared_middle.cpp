// 가운데는 한 팔만 빌리고, 빌린 팔이 갈 수 있는 데와 다른 팔이 갈 수 있는 데는 겹치지 않는다
#include <cstdio>
#include <cstdlib>

#include "engine/picking/shared_middle.hpp"
#include "srf_engine/math.hpp"

using namespace openarm_recycling;
using srf_manipulation::PlanningScene;

namespace {
void check(bool ok, const char* what) {
  if (!ok) std::fprintf(stderr, "failed: %s\n", what), std::exit(1);
}
}  // namespace

int main() {
  int left = 0, right = 0;
  SharedMiddle middle(0.1);
  check(middle.free() && middle.borrow(&left) && !middle.free(), "the first arm borrows it");
  check(!middle.borrow(&right) && !middle.held_by(&right), "the other arm does not get it");
  middle.give_back(&right);
  check(middle.held_by(&left), "only the arm that has it gives it back");
  middle.give_back(&left);
  check(middle.borrow(&right), "then the other arm gets it");
  SharedMiddle fixed(0.0);
  check(!fixed.free() && !fixed.borrow(&left), "a middle of no width is never lent");

  PlanningScene::Map map;
  map.voxel_size = 0.01, map.low = {-60, -60, 0}, map.size = {120, 120, 1};
  map.cells.assign(120 * 120, PlanningScene::Cell::kFree);
  for (const double turned : {0.0, srf_engine::math::kPi / 2}) {
    const srf_engine::msgs::Transform robot{{0.0, 0.0, 0.0}, srf_engine::math::from_yaw(turned)};
    const auto apart = [&](const SharedMiddle::Map& a, const SharedMiddle::Map& b) {  // 앞쪽에서, 어느 두 빈 칸도 2 cm 안에 없다
      for (int x = 0; x < 120; ++x) for (int y = 0; y < 120; ++y) {
        const auto at = srf_engine::math::apply(srf_engine::math::inverse(robot), srf_engine::msgs::Vector3{(x - 59.5) * 0.01, (y - 59.5) * 0.01, 0.0});
        if (at.x < 0.17 || a.cells[static_cast<std::size_t>(y * 120 + x)] != PlanningScene::Cell::kFree) continue;
        for (int i = std::max(0, x - 2); i <= std::min(119, x + 2); ++i) for (int j = std::max(0, y - 2); j <= std::min(119, y + 2); ++j) if (b.cells[static_cast<std::size_t>(j * 120 + i)] == PlanningScene::Cell::kFree) return false;
      }
      return true;
    };
    check(apart(middle.whole(map, robot, true), middle.own(map, robot, false)), "the left arm in the middle, the right one outside");
    check(apart(middle.own(map, robot, true), middle.whole(map, robot, false)), "the right arm in the middle, the left one outside");
    check(apart(middle.own(map, robot, true), middle.own(map, robot, false)) && apart(fixed.own(map, robot, true), fixed.own(map, robot, false)), "both outside");
    check(!apart(middle.whole(map, robot, true), middle.whole(map, robot, false)), "both in the middle would meet: that is why only one may");
  }
  std::puts("ok");
}
