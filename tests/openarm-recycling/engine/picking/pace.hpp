#pragma once
// 길 하나의 빠르기
namespace openarm_recycling {

struct Pace {
  double speed = 0.8;         // rad/s: 가장 멀리 가는 관절
  double acceleration = 3.0;  // rad/s²
};

}  // namespace openarm_recycling
