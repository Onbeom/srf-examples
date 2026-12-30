#pragma once
// 팔이 시킨 자리를 얼마나 늦게 따라가나. 도는 동안 제 움직임에서 잰다: 제어기나 팔이 바뀌면 이 값도 바뀐다
#include "srf_manipulation/joints.hpp"

namespace openarm_recycling {

class FollowLag {
 public:
  explicit FollowLag(double guess) : seconds_(guess) {}  // guess: 처음 움직이기 전까지 (s)
  // 제어기가 알린 것마다. behind: 시킨 자리 − 있는 자리, 무게에 처지는 몫은 빼고 (rad)
  void update(double time, const srf_manipulation::Joints& desired, const srf_manipulation::Joints& behind);
  [[nodiscard]] double seconds() const { return seconds_; }

 private:
  double seconds_;
  double last_time_ = 0.0;
  srf_manipulation::Joints last_;
};

}  // namespace openarm_recycling
