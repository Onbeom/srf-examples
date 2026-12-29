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
  const ItemCounter counter(srf_engine::yaml::parse("{bins: {rest_bin: other}, bin_inside: [0.47, 0.41, 0.57]}"));
  place(world, "rest_bin", 2.0, 0.0, 0.0, 1.5707963);
  std::vector<LineItem> items(4);
  const char* names[] = {"inside", "beside", "above", "gone"};
  for (std::size_t i = 0; i < 4; ++i) items[i].name = names[i], items[i].item.kind = "can";
  place(world, "inside", 2.0, 0.22, 0.1);   // 통이 돌아 있어 y 로 ±0.235 까지 안이다
  place(world, "beside", 2.22, 0.0, 0.05);  // x 로는 ±0.205 까지
  place(world, "above", 2.0, 0.0, 0.9);
  counter.update(world, items);
  check(items[0].ended == "rest_bin", "an item in a turned bin is in the bin");
  check(items[1].ended == "floor", "an item beside the bin is on the floor");
  check(items[2].ended.empty() && items[3].ended.empty(), "an item above the bin, or not in the world, has not ended");
  check(counter.report(items) == "can: floor 1 line 2 rest_bin 1\n", "the report counts each place");
  std::puts("ok");
}
