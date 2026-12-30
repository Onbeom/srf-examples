// 가운데에서 만나는 두 길은 함께 못 가고, 때가 다르면 간다. 한 팔이 밖에 있으면 두 팔이 갈 수 있는 데는 겹치지 않는다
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
  // 관절 하나짜리 두 팔: 0 은 밖, 1 은 가운데. 둘 다 0.8 을 넘으면 닿는다
  SharedMiddle middle(0.1);
  const auto apart = [](const srf_manipulation::Pose& pose) { return pose.at("left") < 0.8 || pose.at("right") < 0.8; };
  const auto way = [](const char* joint, double start, std::vector<double> through) {  // 1 초에 한 점
    Motion motion;
    for (std::size_t k = 0; k < through.size(); ++k) motion.add(static_cast<double>(k), {through[k]});
    return ArmWay({joint}, {{start, motion}}, [](const srf_manipulation::Joints& q) { return q[0] > 0.0; });
  };
  check(middle.enter(&left, way("left", 1.0, {0.0, 1.0, 0.0}), 0.0, apart), "the first arm goes in");
  check(!middle.enter(&right, way("right", 1.0, {0.0, 1.0, 0.0}), 0.0, apart), "the other arm would meet it");
  check(!middle.enter(&right, way("right", 1.9, {0.0, 1.0, 0.0}), 0.0, apart), "a little later still");
  check(middle.enter(&right, way("right", 1.0, {0.0, 0.5, 0.0}), 0.0, apart), "both in it, but apart");
  check(middle.enter(&right, way("right", 3.0, {0.0, 1.0, 0.0}), 0.0, apart), "when the first one is out again");
  check(!middle.enter(&left, way("left", 1.0, {0.0, 1.0}), 0.0, apart), "an arm that stays there is in the way");
  middle.stand(&left, way("left", 0.0, {1.0}));
  check(!middle.enter(&right, way("right", 9.0, {0.0, 1.0, 0.0}), 5.0, apart), "one that stands there too");
  SharedMiddle fixed(0.0);

  PlanningScene::Map map;
  map.voxel_size = 0.01, map.low = {-60, -60, 0}, map.size = {120, 120, 1};
  map.cells.assign(120 * 120, PlanningScene::Cell::kFree);
  for (const double turned : {0.0, srf_engine::math::kPi / 2}) {
    const srf_engine::msgs::Transform robot{{0.0, 0.0, 0.0}, srf_engine::math::from_yaw(turned)};
    const auto separate = [&](const SharedMiddle::Map& a, const SharedMiddle::Map& b) {  // 앞쪽에서, 어느 두 빈 칸도 2 cm 안에 없다
      for (int x = 0; x < 120; ++x) for (int y = 0; y < 120; ++y) {
        const auto at = srf_engine::math::apply(srf_engine::math::inverse(robot), srf_engine::msgs::Vector3{(x - 59.5) * 0.01, (y - 59.5) * 0.01, 0.0});
        if (at.x < 0.17 || a.cells[static_cast<std::size_t>(y * 120 + x)] != PlanningScene::Cell::kFree) continue;
        for (int i = std::max(0, x - 2); i <= std::min(119, x + 2); ++i) for (int j = std::max(0, y - 2); j <= std::min(119, y + 2); ++j) if (b.cells[static_cast<std::size_t>(j * 120 + i)] == PlanningScene::Cell::kFree) return false;
      }
      return true;
    };
    check(separate(middle.whole(map, robot, true), middle.own(map, robot, false)), "the left arm in the middle, the right one outside");
    check(separate(middle.own(map, robot, true), middle.whole(map, robot, false)), "the right arm in the middle, the left one outside");
    check(separate(middle.own(map, robot, true), middle.own(map, robot, false)) && separate(fixed.own(map, robot, true), fixed.own(map, robot, false)), "both outside");
    check(!separate(middle.whole(map, robot, true), middle.whole(map, robot, false)), "both in the middle could meet: that is why their times are compared");
  }
  std::puts("ok");
}
