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
  void move_back_robots(double by);  // 로봇과 그 받침대 · 통을 벨트에서 이만큼 더 멀리 (− 는 가까이)
  void turn_robot(const std::string& name, double by);  // rad: 제자리에서 물건이 오는 쪽 (−x) 으로. 받침대와 통은 그대로
  void widen_belt(double by);        // 컨베이어의 폭을 이 배로

 private:
  srf_simulator::WorldConfig config_;
};

}  // namespace openarm_recycling
