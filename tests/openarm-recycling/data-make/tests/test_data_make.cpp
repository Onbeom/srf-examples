// 정답의 두 식: 늘인 물건의 크기, 화면에서의 긴 축
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "items/item_shop.hpp"
#include "output/picture_writer.hpp"

using namespace openarm_recycling::data_make;

namespace {
void check(bool ok, const char* what) {
  if (!ok) std::fprintf(stderr, "failed: %s\n", what), std::exit(1);
}

void stretched_item() {
  const auto shop = [](double along) {
    const auto text = R"({prints: [package://srf_simulator/textures/paper.jpg], kinds: {can: {share: 1, crushed: 0, files: [package://srf_simulator/objects/plain_can.yaml, package://srf_simulator/objects/plain_can_crushed.yaml], across: [1, 1], flat: [1, 1], look: {}, along: [)" + std::to_string(along) + ", " + std::to_string(along) + "]}}}";
    Dice dice(1);
    return ItemShop(srf_engine::yaml::parse(text), "", srf_simulator::with_simulator_package({})).make(dice);
  };
  const Item one = shop(1.0), two = shop(2.0);
  check(!one.crushed && one.kind == "can", "a share of 0 crushed gives no crushed can");
  check(one.height > 0.08 && std::abs(two.height - 2.0 * one.height) < 1e-6 && std::abs(two.radius - one.radius) < 1e-6, "only the length is doubled");
}

void axis_on_the_picture() {
  srf_simulator::render::Camera lens;
  lens.fx = lens.fy = 300.0;
  Thing thing;
  thing.center = {0.0, 0.0, 1.0}, thing.axis = {std::cos(0.5), std::sin(0.5), 0.0}, thing.height = 0.1;  // 카메라 앞 1 m
  check(std::abs(PictureWriter::axis_deg(lens, thing).as_double() - 0.5 * 180.0 / 3.14159265358979) < 0.01, "the angle is measured from x towards y (down)");
  thing.axis = {0.0, 0.0, 1.0};
  check(PictureWriter::axis_deg(lens, thing).is_null(), "an axis that points at the camera has no angle");
}
}  // namespace

int main() {
  stretched_item();
  axis_on_the_picture();
  std::puts("ok");
}
