#pragma once
// 벨트 줄의 월드 파일: 배치 (one_of) 를 고르고, 벨트를 세우거나 로봇을 받침대째 높인다
#include <string>

#include "srf_simulator/config/world_config.hpp"

namespace openarm_recycling {

class LineWorld {
 public:
  LineWorld(const std::string& file, const std::string& layout, const srf_simulator::Paths& paths);  // layout: 비면 적힌 그대로

  [[nodiscard]] const srf_simulator::WorldConfig& config() const { return config_; }
  [[nodiscard]] srf_simulator::WorldConfig& config() { return config_; }
  [[nodiscard]] double belt_speed() const;  // m/s
  void stop_belt();
  void raise_robots(double by);  // m: 받침대 (stand_ 로 시작하는 물건) 와 그 위의 로봇을

 private:
  srf_simulator::WorldConfig config_;
};

}  // namespace openarm_recycling
