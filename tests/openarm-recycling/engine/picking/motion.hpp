#pragma once
// 시각이 붙은 관절의 길. 제어기처럼 점 사이는 곧게 간다
#include <utility>
#include <vector>

#include "engine/picking/pace.hpp"
#include "srf_manipulation/joints.hpp"

namespace openarm_recycling {

struct Motion {
  std::vector<double> times;  // s: 보낸 때부터
  std::vector<srf_manipulation::Joints> points;

  void then(const Motion& next);  // 이어서
  void add(double time, srf_manipulation::Joints q) { times.push_back(time), points.push_back(std::move(q)); }
  [[nodiscard]] double end() const { return times.empty() ? 0.0 : times.back(); }
  [[nodiscard]] srf_manipulation::Joints at(double time) const;  // 그 앞에는 처음에, 뒤에는 끝에
  [[nodiscard]] std::pair<double, Motion> after(double time) const;  // 그때부터의 점들: 첫 점의 시각과, 거기서부터 센 길
  [[nodiscard]] double fastest() const;  // 가장 빠른 관절 (rad/s)

  // 곧게 (관절값으로), 천천히 떠나 천천히 닿는다. begin: 첫 점의 시각
  [[nodiscard]] static Motion straight(const srf_manipulation::Joints& from, const srf_manipulation::Joints& to, const Pace& pace, double begin = 0.0);
};

}  // namespace openarm_recycling
