#pragma once
// 시뮬레이터의 손목 깊이 카메라 (D405): 부를 때 그 자리에서 한 장을 그린다
#include <string>

#include "camera/depth_noise.hpp"
#include "camera/scene_eye.hpp"
#include "engine/seeing/hand_eye.hpp"

namespace openarm_recycling {

class WristCamera : public HandEye {
 public:
  // tip: 손끝의 링크, noisy: 진짜 깊이 카메라처럼 흠이 있다. eye 의 것이 모두 이것보다 오래 산다
  WristCamera(SceneEye eye, std::string tip, bool noisy) : eye_(std::move(eye)), tip_(std::move(tip)), noisy_(noisy) {}
  [[nodiscard]] std::optional<DepthPicture> look() override;

 private:
  const SceneEye eye_;
  const std::string tip_;
  const bool noisy_;
  DepthNoise noise_;
};

}  // namespace openarm_recycling
