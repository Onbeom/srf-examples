#include "engine/picking/motion.hpp"

#include <algorithm>
#include <cmath>

namespace openarm_recycling {

using srf_manipulation::Joints;

void Motion::then(const Motion& next) {
  const double from = end();
  for (std::size_t k = 1; k < next.points.size(); ++k) add(from + next.times[k], next.points[k]);
}

Joints Motion::at(double time) const {
  const auto next = static_cast<std::size_t>(std::lower_bound(times.begin(), times.end(), time) - times.begin());
  if (next == 0) return points.front();
  if (next == times.size()) return points.back();
  Joints q = points[next - 1];
  const double done = (time - times[next - 1]) / (times[next] - times[next - 1]);
  for (std::size_t j = 0; j < q.size(); ++j) q[j] += (points[next][j] - q[j]) * done;
  return q;
}

std::pair<double, Motion> Motion::after(double time) const {
  const auto first = static_cast<std::size_t>(std::lower_bound(times.begin(), times.end(), time - 1e-6) - times.begin());
  std::pair<double, Motion> out{first < times.size() ? times[first] : end(), {}};
  for (std::size_t k = first; k < points.size(); ++k) out.second.add(times[k] - out.first, points[k]);
  return out;
}

double Motion::fastest() const {
  double out = 0.0;
  for (std::size_t k = 1; k < points.size(); ++k)
    for (std::size_t j = 0; j < points[k].size(); ++j) out = std::max(out, std::abs(points[k][j] - points[k - 1][j]) / (times[k] - times[k - 1]));
  return out;
}

Motion Motion::straight(const Joints& from, const Joints& to, const Pace& pace, double begin) {
  constexpr double kStep = 0.05;
  double way = 0.0;
  for (std::size_t j = 0; j < from.size(); ++j) way = std::max(way, std::abs(to[j] - from[j]));
  const double speed = std::min(pace.speed, std::sqrt(way * pace.acceleration)), ramp = speed / pace.acceleration;  // 짧은 길은 다 빨라지기 전에 늦춘다
  const double total = way > 1e-6 ? way / speed + ramp : 0.0;
  Motion out;
  const int steps = static_cast<int>(std::ceil(total / kStep));
  out.add(begin, steps > 0 ? from : to);
  for (int i = 1; i <= steps; ++i) {
    const double t = total * i / steps, left = total - t;
    const double done = t < ramp ? pace.acceleration * t * t / 2 : left < ramp ? way - pace.acceleration * left * left / 2 : speed * (t - ramp / 2);
    Joints q = from;
    for (std::size_t j = 0; j < q.size(); ++j) q[j] += (to[j] - from[j]) * std::clamp(done / way, 0.0, 1.0);
    out.add(begin + t, i < steps ? std::move(q) : to);  // 끝은 꼭 to 다: 부르는 쪽이 다 왔는지 견준다
  }
  return out;
}

}  // namespace openarm_recycling
