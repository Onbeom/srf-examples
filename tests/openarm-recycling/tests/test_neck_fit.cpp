// 좁아지는 물건은 몸통과 목으로 나뉘고, 곧은 물건은 그대로다
#include <cmath>
#include <cstdio>

#include "items/neck_fit.hpp"
#include "srf_simulator/mesh/mesh.hpp"

using namespace openarm_recycling;
using srf_simulator::SolidPart;
using srf_simulator::SolidShape;

namespace {
SolidPart drawn(double half, double z0, double height) {
  SolidPart part;
  part.shape = SolidShape::Mesh, part.collides = false, part.mesh = srf_simulator::rounded_box(half, half, height / 2, 0.001);
  part.a = part.b = half, part.z0 = z0 + height / 2, part.height = height;  // 메시의 원점은 가운데
  return part;
}

SolidPart collider(double height) {
  SolidPart part;
  part.shape = SolidShape::Box, part.a = part.b = 0.045, part.height = height, part.visible = false;
  return part;
}
}  // namespace

int main() {
  Item bottle, box;
  bottle.config.parts.emplace_back("hull", collider(0.20));
  bottle.config.parts.emplace_back("body", drawn(0.045, 0.0, 0.15));
  bottle.config.parts.emplace_back("top", drawn(0.015, 0.15, 0.05));
  box.config.parts.emplace_back("hull", collider(0.20));
  box.config.parts.emplace_back("body", drawn(0.045, 0.0, 0.20));

  const bool split = NeckFit::add(bottle);
  const auto &body = bottle.config.parts.front().second, &neck = bottle.config.parts.back().second;
  const auto is = [](double a, double b) { return std::abs(a - b) < 0.004; };
  if (!split || bottle.config.parts.back().first != NeckFit::kPart || body.a != 0.045 || !is(body.height, 0.15) || !is(neck.a, 0.015) || std::abs(neck.z0 + neck.height - 0.20) > 1e-9)
    return std::fprintf(stderr, "failed: bottle split %d, body %.3f high, neck half %.3f from %.3f\n", split, body.height, neck.a, neck.z0), 1;
  if (NeckFit::add(bottle)) return std::fputs("failed: a second neck\n", stderr), 1;
  if (NeckFit::add(box) || box.config.parts.size() != 2) return std::fputs("failed: a straight box got a neck\n", stderr), 1;
  std::puts("ok");
}
