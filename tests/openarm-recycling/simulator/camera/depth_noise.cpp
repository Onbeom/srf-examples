#include "camera/depth_noise.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace openarm_recycling {

void DepthNoise::add(srf_simulator::render::Frame& frame) {
  constexpr int kStep = 15, kEdge = 2;                                   // mm: 곁과 이만큼 다르면 가장자리다, px: 거기서 이 안
  constexpr double kHole = 0.7, kShine = 235.0, kLost = 0.9, kShake = 0.02;  // 구멍이 날 몫, 이보다 밝으면 번쩍임, 거기서 빠질 몫, 50 cm 에서의 떨림
  const auto before = frame.depth_mm;
  const auto at = [&](int u, int v) { return static_cast<std::size_t>(std::clamp(v, 0, frame.height - 1)) * static_cast<std::size_t>(frame.width) + static_cast<std::size_t>(std::clamp(u, 0, frame.width - 1)); };
  std::uniform_real_distribution<> chance;
  std::normal_distribution<> shake;
  for (int v = 0; v < frame.height; ++v) for (int u = 0; u < frame.width; ++u) {
    const auto k = at(u, v);
    if (before[k] == 0) continue;
    const bool edge = std::ranges::any_of(std::array{at(u - kEdge, v), at(u + kEdge, v), at(u, v - kEdge), at(u, v + kEdge)}, [&](std::size_t other) { return std::abs(before[other] - before[k]) > kStep; });
    const bool shines = std::min({frame.rgb[3 * k], frame.rgb[3 * k + 1], frame.rgb[3 * k + 2]}) > kShine;
    if ((edge && chance(dice_) < kHole) || (shines && chance(dice_) < kLost)) {
      frame.depth_mm[k] = 0;
      continue;
    }
    const double z = before[k];  // 오차는 거리의 제곱으로 큰다
    frame.depth_mm[k] = static_cast<std::uint16_t>(std::max(0.0, std::round(z + shake(dice_) * kShake * z * z / 500.0 / 3.0)));  // 2 % 를 세 시그마로
  }
}

}  // namespace openarm_recycling
