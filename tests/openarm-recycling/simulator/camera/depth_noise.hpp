#pragma once
// 깊이 카메라의 흠을 그림에 넣는다: 가장자리의 구멍, 번쩍이는 데의 빠진 점, 멀수록 큰 떨림
//   shortcut: 값은 D405 의 자료 (50 cm 에서 2 %) 에서 어림한 것이다. 진짜 D405 로 캔과 병을 찍어 맞춘다
#include <random>

#include "srf_simulator/render/scene_renderer.hpp"

namespace openarm_recycling {

class DepthNoise {
 public:
  void add(srf_simulator::render::Frame& frame);  // frame.depth_mm 을 고친다

 private:
  std::mt19937 dice_{1};
};

}  // namespace openarm_recycling
