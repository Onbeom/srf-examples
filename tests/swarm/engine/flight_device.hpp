#pragma once
// 드론의 비행 컨트롤러가 앉는 자리: 진짜 드론은 드라이버가, 시뮬레이터는 simulator/hardwares/simulated_flight.hpp 가 구현한다
#include <optional>

#include "engine/flight.hpp"
#include "srf_engine/hardware/hardware.hpp"

namespace swarm {

class FlightDevice : public srf_engine::hardware::Hardware {
 public:
  [[nodiscard]] virtual std::optional<Vec3> position() const = 0;  // m, 떼가 같이 쓰는 세계 좌표 (x 동 · y 북 · z 위). 없음 = 아직 · 이제 모른다
  virtual void set_velocity(const Vec3& velocity) = 0;  // m/s, 세계 좌표. 계속 불러야 한다: 끊기면 그 자리에 선다
};

}  // namespace swarm
