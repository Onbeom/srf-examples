// 물건이 끝난 자리: 돌려 놓은 통 안 · 통 옆의 바닥 · 아직 벨트 위
#include <cstdio>
#include <cstdlib>

#include "items/item_counter.hpp"
#include "srf_simulator/objects/solid/solid.hpp"

using namespace openarm_recycling;

namespace {
void check(bool ok, const char* what) {
  if (!ok) std::fprintf(stderr, "failed: %s\n", what), std::exit(1);
}

void place(srf_simulator::World& world, const std::string& name, double x, double y, double z, double yaw = 0.0) {
  auto body = std::make_unique<srf_simulator::Solid>(srf_simulator::SolidShape::Box, 0.02, 0.02, 0.04, 0.1, std::array<double, 3>{1.0, 1.0, 1.0});
  body->name = name, body->pose = {x, y, yaw}, body->z = z;
  world.add(std::move(body));
}
}  // namespace

int main() {
  srf_simulator::World world;
  const auto bins = LineBin::all(srf_engine::yaml::parse("{bins: {metal_bin: {kinds: [metal], arm: left, inside: [0.35, 0.35]}, rest_bin: {kinds: [glass, other], inside: [0.47, 0.41]}}, bin_top: 0.6}"), {"one", "two"});
  check(bins.size() == 3 && bins[1].name == "metal_bin_2" && bins[1].robot == "two" && bins[2].name == "rest_bin" && bins[2].robot.empty(), "each robot gets its own bins, the last one belongs to nobody");
  const ItemCounter counter(bins);
  place(world, "rest_bin", 2.0, 0.0, 0.0, 1.5707963), place(world, "metal_bin_1", -1.0, 0.0, 0.0), place(world, "metal_bin_2", 1.0, 0.0, 0.0);
  std::vector<LineItem> items(7);
  const char* names[] = {"inside", "beside", "above", "gone", "picked", "glass", "astray"};
  for (std::size_t i = 0; i < 7; ++i) items[i].name = names[i], items[i].item.kind = i < 5 ? "metal" : "glass";
  place(world, "inside", 2.0, 0.22, 0.1);   // 통이 돌아 있어 y 로 ±0.235 까지 안이다
  place(world, "beside", 2.22, 0.0, 0.05);  // x 로는 ±0.205 까지
  place(world, "above", 2.0, 0.0, 0.9);
  place(world, "picked", 1.1, 0.1, 0.1), place(world, "glass", 2.0, 0.0, 0.3), place(world, "astray", -1.0, 0.0, 0.3);
  counter.update(world, items);
  check(items[0].ended == "rest_bin", "an item in a turned bin is in the bin");
  check(items[1].ended == "floor", "an item beside the bin is on the floor");
  check(items[2].ended.empty() && items[3].ended.empty(), "an item above the bin, or not in the world, has not ended");
  check(counter.report(items) == "glass: right 1, wrong 1, missed 0 | metal_bin_1 1 rest_bin 1\nmetal: right 1, wrong 0, missed 2 | floor 1 line 2 metal_bin_2 1 rest_bin 1\n", "the report counts right, wrong, missed and each place");
  std::puts("ok");
}
