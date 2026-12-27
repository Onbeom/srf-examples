#pragma once
// 배터리를 재는 부품이 앉는 자리: 비행 컨트롤러의 전원 모듈이나 스마트 배터리. 시뮬레이터는 simulator/hardwares/simulated_battery.hpp
#include <optional>

#include "srf_engine/hardware/hardware.hpp"

namespace swarm {

struct Battery {
  double charge = 0.0;   // 0 ~ 1
  double voltage = 0.0;  // V
};

class BatteryDevice : public srf_engine::hardware::Hardware {
 public:
  [[nodiscard]] virtual std::optional<Battery> battery() const = 0;  // 없음 = 모른다
};

}  // namespace swarm
