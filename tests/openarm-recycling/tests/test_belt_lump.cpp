// 깊이 그림에서 벨트 위의 상자를 찾는다: 가운데 · 폭 · 높이, 곁의 것과 손가락은 빼고
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "engine/seeing/belt_lump.hpp"
#include "srf_engine/math.hpp"

using namespace openarm_recycling;
using srf_engine::msgs::Transform;

namespace {
void check(bool ok, const char* what) {
  if (!ok) std::fprintf(stderr, "failed: %s\n", what), std::exit(1);
}

struct Box {
  double x, y, half_x, half_y, top;
};

// 똑바로 아래를 보는 카메라가 벨트 (z = 0) 와 상자들을 본 그림
DepthPicture picture(const std::vector<Box>& boxes, double high) {
  DepthPicture out{320, 180, 162.0, 162.0, 160.0, 90.0, {}, {{0.0, 0.0, high}, srf_engine::math::from_axis_angle({1.0, 0.0, 0.0}, srf_engine::math::kPi)}, 0.0};
  for (int v = 0; v < out.height; ++v) for (int u = 0; u < out.width; ++u) {
    double z = high;
    for (const auto& box : boxes) {
      const double depth = high - box.top, x = (u - out.cx) / out.fx * depth, y = -(v - out.cy) / out.fy * depth;
      if (std::abs(x - box.x) < box.half_x && std::abs(y - box.y) < box.half_y) z = std::min(z, depth);
    }
    out.mm.push_back(static_cast<std::uint16_t>(std::lround(z * 1000.0)));
  }
  return out;
}
}  // namespace

int main() {
  const Transform far_hand{{0.0, 0.0, 1.0}, srf_engine::math::from_axis_angle({1.0, 0.0, 0.0}, srf_engine::math::kPi)};
  const auto one = picture({{0.03, 0.02, 0.05, 0.03, 0.06}, {-0.15, 0.0, 0.03, 0.03, 0.05}}, 0.4);
  const auto lump = BeltLump::find(one, {0.02, 0.0, 0.0}, srf_engine::math::kPi / 2, 0.0, far_hand, 0.044);  // y 쪽으로 닫는다
  check(lump && std::hypot(lump->center.x - 0.03, lump->center.y - 0.02) < 0.004, "the middle of the box");
  check(std::abs(lump->center.z - 0.06) < 0.002 && std::abs(lump->wide - 0.06) < 0.008 && std::abs(lump->along - 0.1) < 0.008 && lump->wide_seen && lump->along_seen, "its height and its sides, not the box beside it");
  check(!BeltLump::find(one, {0.03, -0.12, 0.0}, 0.0, 0.0, far_hand, 0.044), "nothing where nobody knows of a thing");
  const auto cut = BeltLump::find(picture({{0.33, 0.0, 0.08, 0.03, 0.06}}, 0.4), {0.3, 0.0, 0.0}, 0.0, 0.0, far_hand, 0.044);
  check(cut && !cut->wide_seen && cut->along_seen, "a box over the edge of the picture");
  const Transform hand{{0.0, 0.0, 0.25}, far_hand.rotation};
  check(holds(picture({{0.0, 0.0, 0.02, 0.02, 0.27}}, 0.4), hand) && !holds(one, hand), "a thing between the fingers, and none");
  std::puts("ok");
}
