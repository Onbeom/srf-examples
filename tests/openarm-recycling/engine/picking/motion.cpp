#include "engine/picking/motion.hpp"

#include <algorithm>
#include <cmath>

namespace openarm_recycling {

using srf_manipulation::Joints;

double Motion::fastest() const {
  double out = 0.0;
  for (std::size_t k = 1; k < points.size(); ++k)
    for (std::size_t j = 0; j < points[k].size(); ++j) out = std::max(out, std::abs(points[k][j] - points[k - 1][j]) / (times[k] - times[k - 1]));
  return out;
}

Motion Motion::straight(const Joints& from, const Joints& to, double begin) {
  constexpr double kStep = 0.05;
  double way = 0.0;
  for (std::size_t j = 0; j < from.size(); ++j) way = std::max(way, std::abs(to[j] - from[j]));
  const double speed = std::min(kSpeed, std::sqrt(way * kAcceleration)), ramp = speed / kAcceleration;  // 짧은 길은 다 빨라지기 전에 늦춘다
  const double total = way > 1e-6 ? way / speed + ramp : 0.0;
  Motion out;
  out.add(begin, from);
  const int steps = static_cast<int>(std::ceil(total / kStep));
  for (int i = 1; i <= steps; ++i) {
    const double t = total * i / steps, left = total - t;
    const double done = t < ramp ? kAcceleration * t * t / 2 : left < ramp ? way - kAcceleration * left * left / 2 : speed * (t - ramp / 2);
    Joints q = from;
    for (std::size_t j = 0; j < q.size(); ++j) q[j] += (to[j] - from[j]) * std::clamp(done / way, 0.0, 1.0);
    out.add(begin + t, std::move(q));
  }
  return out;
}

}  // namespace openarm_recycling
