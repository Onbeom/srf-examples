#include "engine/seeing/belt_lump.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "srf_engine/math.hpp"

namespace openarm_recycling {

namespace math = srf_engine::math;
using srf_engine::msgs::Vector3;

namespace {
constexpr int kEvery = 2;                           // px: 이만큼 건너 본다
constexpr double kNearest = 0.07, kFarthest = 0.5;  // m: D405 의 깊이가 되는 데

// 그림의 한 점. 못 재는 거리면 false
bool point(const DepthPicture& picture, int u, int v, Vector3& out) {
  const double z = picture.mm[static_cast<std::size_t>(v) * static_cast<std::size_t>(picture.width) + static_cast<std::size_t>(u)] / 1000.0;
  if (z < kNearest || z > kFarthest) return false;
  out = math::apply(picture.world_from_optical, Vector3{(u - picture.cx) / picture.fx * z, (v - picture.cy) / picture.fy * z, z});
  return true;
}
}  // namespace

std::optional<BeltLump> BeltLump::find(const DepthPicture& picture, const Vector3& near, double closing, double top, const srf_engine::msgs::Transform& hand, double finger) {
  constexpr double kCell = 0.005, kAbove = 0.008, kTallest = 0.35, kOff = 0.05;  // m: 벨트에서 이만큼 솟아야 물건이다, near 에서 이 안에 있어야 그 물건이다
  constexpr int kHalf = 40, kSide = 2 * kHalf + 1;                               // 칸: near 의 둘레 20 cm
  struct Cell {
    double high = 0.0;
    bool cut = false, taken = false;  // cut: 여기서 물건이 가려졌거나 그림이 끝났다
  };
  std::vector<Cell> cells(kSide * kSide);
  const auto hand_from_world = math::inverse(hand);
  const double c = std::cos(closing), s = std::sin(closing);
  const auto of_hand = [&](const Vector3& p) {
    const auto own = math::apply(hand_from_world, p);
    return own.z < -0.02 || (std::abs(own.x) < 0.045 && std::abs(own.y) > finger - 0.006 && std::abs(own.y) < finger + 0.05 && own.z < 0.015);
  };
  const auto cut = [&](int u, int v) {  // 이 점의 곁이 손이거나 그림의 끝이다. 깊이 카메라는 가장자리에 구멍이 나니 그 너머를 본다
    for (const auto& [du, dv] : {std::pair{-kEvery, 0}, {kEvery, 0}, {0, -kEvery}, {0, kEvery}}) for (int step = 2; step <= 6; ++step) {
      const int x = u + step * du, y = v + step * dv;
      if (x < 0 || y < 0 || x >= picture.width || y >= picture.height) return true;
      if (Vector3 p; point(picture, x, y, p)) {
        if (of_hand(p)) return true;
        break;
      }
    }
    return false;
  };
  for (int v = 0; v < picture.height; v += kEvery) for (int u = 0; u < picture.width; u += kEvery) {
    Vector3 p;
    if (!point(picture, u, v, p) || p.z < top + kAbove || p.z > top + kTallest || of_hand(p)) continue;
    const double dx = p.x - near.x, dy = p.y - near.y;
    const int i = static_cast<int>(std::lround((dx * c + dy * s) / kCell)) + kHalf, j = static_cast<int>(std::lround((-dx * s + dy * c) / kCell)) + kHalf;  // i: 닫히는 쪽
    if (i < 0 || j < 0 || i >= kSide || j >= kSide) continue;
    auto& cell = cells[static_cast<std::size_t>(j * kSide + i)];
    cell.high = std::max(cell.high, p.z), cell.cut = cell.cut || cut(u, v);
  }
  int start = -1;
  double nearest = kOff;
  for (int k = 0; k < kSide * kSide; ++k) {
    const double off = kCell * std::hypot(k % kSide - kHalf, k / kSide - kHalf);
    if (cells[static_cast<std::size_t>(k)].high > 0.0 && off < nearest) nearest = off, start = k;
  }
  if (start < 0) return std::nullopt;
  std::vector<int> lump{start};
  cells[static_cast<std::size_t>(start)].taken = true;
  int low_i = kSide, high_i = 0, low_j = kSide, high_j = 0;
  BeltLump out;
  for (std::size_t n = 0; n < lump.size(); ++n) {
    const int i = lump[n] % kSide, j = lump[n] / kSide;
    low_i = std::min(low_i, i), high_i = std::max(high_i, i), low_j = std::min(low_j, j), high_j = std::max(high_j, j);
    out.center.z = std::max(out.center.z, cells[static_cast<std::size_t>(lump[n])].high);
    for (int dj = -1; dj <= 1; ++dj) for (int di = -1; di <= 1; ++di) {
      if (i + di < 0 || j + dj < 0 || i + di >= kSide || j + dj >= kSide) continue;
      const int k = (j + dj) * kSide + i + di;
      if (auto& cell = cells[static_cast<std::size_t>(k)]; cell.high > 0.0 && !cell.taken) cell.taken = true, lump.push_back(k);
    }
  }
  const auto ends_cut = [&](int low, int high, bool wide) {  // 두 끝 중 하나라도 반 넘게 가려졌다. 모서리 하나는 다른 쪽이 잘린 것이다
    for (const int end : {low, high}) {
      int all = 0, hidden = 0;
      for (const int k : lump) if (std::abs((wide ? k % kSide : k / kSide) - end) <= 1) ++all, hidden += cells[static_cast<std::size_t>(k)].cut;
      if (2 * hidden > all) return true;
    }
    return false;
  };
  out.wide_seen = !ends_cut(low_i, high_i, true), out.along_seen = !ends_cut(low_j, high_j, false);
  if (low_i == 0 || high_i == kSide - 1) out.wide_seen = false;
  if (low_j == 0 || high_j == kSide - 1) out.along_seen = false;
  const double a = kCell * ((low_i + high_i) / 2.0 - kHalf), b = kCell * ((low_j + high_j) / 2.0 - kHalf);
  out.center.x = near.x + a * c - b * s, out.center.y = near.y + a * s + b * c;
  out.wide = kCell * (high_i - low_i + 1), out.along = kCell * (high_j - low_j + 1);
  return out;
}

bool holds(const DepthPicture& picture, const srf_engine::msgs::Transform& hand) {
  constexpr int kEnough = 60;  // 점
  const auto hand_from_world = math::inverse(hand);
  int inside = 0;
  for (int v = 0; v < picture.height; v += kEvery) for (int u = 0; u < picture.width; u += kEvery) {
    Vector3 p;
    if (!point(picture, u, v, p)) continue;
    const auto own = math::apply(hand_from_world, p);
    inside += std::abs(own.x) < 0.05 && std::abs(own.y) < 0.036 && own.z > -0.08 && own.z < 0.03;
  }
  return inside >= kEnough;
}

}  // namespace openarm_recycling
