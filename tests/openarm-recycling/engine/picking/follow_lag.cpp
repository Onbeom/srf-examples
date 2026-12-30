#include "engine/picking/follow_lag.hpp"

#include <algorithm>

namespace openarm_recycling {

void FollowLag::update(double time, const srf_manipulation::Joints& desired, const srf_manipulation::Joints& behind) {
  constexpr double kMoves = 0.2, kMost = 0.3, kNew = 0.03;  // rad/s: 이보다 느리면 처짐에 묻힌다, s, 새로 잰 것의 몫: 두 번쯤 움직이면 자리를 잡는다
  const double dt = time - last_time_;
  if (dt > 0.0 && dt < 0.5 && last_.size() == desired.size()) {
    double square = 0.0, along = 0.0;
    for (std::size_t j = 0; j < desired.size(); ++j) {
      const double speed = (desired[j] - last_[j]) / dt;
      square += speed * speed, along += speed * behind[j];
    }
    if (square > kMoves * kMoves) seconds_ += kNew * (std::clamp(along / square, 0.0, kMost) - seconds_);
  }
  last_time_ = time, last_ = desired;
}

}  // namespace openarm_recycling
