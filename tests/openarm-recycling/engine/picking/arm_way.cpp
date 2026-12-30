#include "engine/picking/arm_way.hpp"

namespace openarm_recycling {

std::vector<srf_manipulation::Pose> ArmWay::inside(double time, double slack) const {
  std::vector<srf_manipulation::Pose> out;
  for (std::size_t k = 0; k < stays_.size(); ++k) {
    const auto& stay = stays_[k];
    const bool come = k == 0 || stay.at <= time + slack, gone = k + 1 < stays_.size() && !stay.last && stays_[k + 1].at < time - slack;
    if (!stay.inside || !come || gone) continue;
    auto& pose = out.emplace_back();
    for (std::size_t j = 0; j < joints_.size(); ++j) pose[joints_[j]] = stay.q[j];
  }
  return out;
}

}  // namespace openarm_recycling
