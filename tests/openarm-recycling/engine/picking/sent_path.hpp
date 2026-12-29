#pragma once
// 보낸 길 하나: 어느 때 팔이 어디 있어야 하나, 그때 처짐을 얼마나 더 시켰나
#include <algorithm>

#include "engine/picking/motion.hpp"

namespace openarm_recycling {

struct SentPath {
  static constexpr double kBlend = 0.6;  // s: 새로 잰 처짐으로 옮겨 가는 시간

  Motion plan;
  double begin = 0.0;                      // s: 팔이 plan 의 0 초 자리에 있을 때 (App 의 시계)
  double sent = 0.0;                       // s: 보낸 때
  double first = 0.0, last = 0.0;          // s: 보낸 첫 점과 끝 점, 보낸 때부터
  srf_manipulation::Joints before, after;  // rad: 앞의 길이 더하던 처짐 · 이 길이 더하는 처짐

  // 보낸 때부터 t 에 더 시킨 처짐
  [[nodiscard]] srf_manipulation::Joints sag(double t) const {
    auto out = before;
    for (std::size_t j = 0; j < out.size(); ++j) out[j] += (after[j] - before[j]) * std::clamp(std::min(t, last) / kBlend, 0.0, 1.0);
    return out;
  }
};

}  // namespace openarm_recycling
