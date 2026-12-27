#pragma once
// 드론에 단 LED 모듈이 앉는 자리: 비행 컨트롤러와 다른 부품이라 따로 바꿔 끼운다. 시뮬레이터는 simulator/hardwares/simulated_light.hpp
#include <optional>

#include "engine/flight.hpp"
#include "srf_engine/hardware/hardware.hpp"

namespace swarm {

class LightDevice : public srf_engine::hardware::Hardware {
 public:
  virtual void set_color(const Vec3& color) = 0;  // 0 ~ 1
  // 지금 내는 색: 시킨 값이 아니라 모듈에서 읽은 값. 읽을 길이 없는 모듈 (한 방향 LED 띠) 이나 끊긴 모듈은 없음 = 모른다
  [[nodiscard]] virtual std::optional<Vec3> color() const = 0;
};

}  // namespace swarm
