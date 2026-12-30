#pragma once
// 손목의 깊이 카메라. 어디서 오나 (시뮬레이터 · 진짜 카메라) 는 이것이 숨긴다
#include <optional>

#include "engine/seeing/depth_picture.hpp"

namespace openarm_recycling {

class HandEye {
 public:
  virtual ~HandEye() = default;
  [[nodiscard]] virtual std::optional<DepthPicture> look() = 0;  // 지금 찍는다. 부른 스레드가 기다린다. 없으면 못 찍었다
};

}  // namespace openarm_recycling
