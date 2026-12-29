#pragma once
// 시각이 붙은 관절의 길. 제어기처럼 점 사이는 곧게 간다
#include <vector>

#include "srf_manipulation/joints.hpp"

namespace openarm_recycling {

struct Motion {
  std::vector<double> times;  // s: 보낸 때부터
  std::vector<srf_manipulation::Joints> points;

  void add(double time, srf_manipulation::Joints q) { times.push_back(time), points.push_back(std::move(q)); }
  [[nodiscard]] double end() const { return times.empty() ? 0.0 : times.back(); }
  [[nodiscard]] srf_manipulation::Joints at(double time) const;  // 점 사이는 곧게, 처음의 앞과 끝의 뒤는 그 점
  [[nodiscard]] double fastest() const;  // 가장 빠른 관절 (rad/s)

  static constexpr double kSpeed = 0.8;         // rad/s. 제어기의 한계 1.0 에서 처짐을 고쳐 가는 몫을 남긴다
  static constexpr double kAcceleration = 3.0;  // rad/s²
  // 곧게 (관절값으로), 천천히 떠나 천천히 닿는다. begin: 첫 점의 시각
  [[nodiscard]] static Motion straight(const srf_manipulation::Joints& from, const srf_manipulation::Joints& to, double begin = 0.0);
};

}  // namespace openarm_recycling
