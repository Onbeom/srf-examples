#pragma once
// 한 팔이 언제 어디에 있나: 이어 가는 길들과 떠나는 때. 첫 길 앞에는 그 처음에, 마지막 길 뒤에는 그 끝에 서 있다
#include <string>
#include <vector>

#include "engine/picking/motion.hpp"
#include "srf_manipulation/self_collision.hpp"

namespace openarm_recycling {

class ArmWay {
 public:
  struct Leg {
    double start;  // s: 떠나는 때 (App 의 시계)
    Motion motion;
  };
  // inside: 이 자세의 팔이 두 팔이 함께 쓰는 데에 들어가 있나
  template <class Inside>
  ArmWay(const std::vector<std::string>& joints, const std::vector<Leg>& legs, const Inside& inside) : joints_(joints) {
    for (const auto& leg : legs) {
      for (std::size_t k = 0; k < leg.motion.points.size(); ++k) stays_.push_back({leg.start + leg.motion.times[k], k + 1 == leg.motion.points.size(), inside(leg.motion.points[k]), leg.motion.points[k]});
    }
  }

  [[nodiscard]] double end() const { return stays_.empty() ? 0.0 : stays_.back().at; }
  // time 의 앞뒤 slack 안에 있을 수 있는, 함께 쓰는 데에 든 자세들. 앞서 끝난 길의 끝도: 다음 길을 못 갔으면 거기 서 있다
  [[nodiscard]] std::vector<srf_manipulation::Pose> inside(double time, double slack) const;

 private:
  struct Stay {
    double at;  // s
    bool last;  // 길 하나의 끝
    bool inside;
    srf_manipulation::Joints q;
  };
  std::vector<std::string> joints_;
  std::vector<Stay> stays_;
};

}  // namespace openarm_recycling
