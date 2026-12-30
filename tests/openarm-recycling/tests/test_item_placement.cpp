// 무른 물건은 난간 사이에 놓인다: 들어가면 그대로, 길면 돌려서
#include <cmath>
#include <cstdio>

#include "items/item_placement.hpp"
#include "srf_simulator/mesh/mesh.hpp"

using namespace openarm_recycling;

namespace {
Item sheet(double half_x, double half_y) {
  Item item;
  srf_simulator::SolidPart part;
  part.shape = srf_simulator::SolidShape::Mesh, part.mesh = srf_simulator::rounded_box(half_x, half_y, 0.01, 0.001), part.z0 = 0.01;
  item.config.parts.emplace_back("sheet", part);
  item.height = 0.02;
  return item;
}
}  // namespace

int main() {
  constexpr double kHalf = 0.17;
  ItemPlacement small, slides, turns;
  const double same = small.between_rails(sheet(0.04, 0.04), 0.05, kHalf), moved = slides.between_rails(sheet(0.1, 0.1), 0.1, kHalf);
  const double turned = turns.between_rails(sheet(0.05, 0.2), 0.0, kHalf);
  if (same != 0.05 || small.yaw != 0.0) return std::fprintf(stderr, "failed: a small one went to %.3f, turned %.2f\n", same, small.yaw), 1;
  if (moved + 0.1 > kHalf || moved < 0.04 || slides.yaw != 0.0) return std::fprintf(stderr, "failed: a wide one went to %.3f, turned %.2f\n", moved, slides.yaw), 1;
  if (0.2 * std::abs(std::cos(turns.yaw)) + 0.05 * std::abs(std::sin(turns.yaw)) + std::abs(turned) > kHalf) return std::fprintf(stderr, "failed: a long one at %.3f, turned %.2f\n", turned, turns.yaw), 1;
  return 0;
}
