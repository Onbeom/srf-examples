#pragma once
// 카메라가 보는 벨트의 한 순간: 그릴 조각들과 물건의 정답. 세상은 학습 그림의 것 (SceneMaker) 이든 벨트 줄 시뮬레이터의 것이든 같다
#include <map>
#include <string>
#include <vector>

#include "items/item.hpp"
#include "scene/thing.hpp"
#include "srf_simulator/render/scene_renderer.hpp"
#include "srf_simulator/world.hpp"

namespace openarm_recycling::data_make {

class BeltScene {
 public:
  BeltScene(const srf_simulator::World& world, const std::map<std::string, Item>& items, double speed);  // items: 월드에서의 이름 → 물건 · speed: 벨트 (m/s). world 가 이것보다 오래 산다

  [[nodiscard]] const std::vector<Thing>& things() const { return things_; }
  [[nodiscard]] const std::vector<srf_simulator::render::Instance>& instances() const { return instances_; }
  [[nodiscard]] std::vector<srf_simulator::render::Instance> shifted(double x) const;  // 벨트와 그 위의 것만 x 만큼 흐른 장면
  [[nodiscard]] double speed() const { return speed_; }

 private:
  std::vector<Thing> things_;
  std::vector<srf_simulator::render::Instance> instances_;
  std::vector<bool> flows_;  // instances_ 마다: 벨트와 같이 흐르나
  double speed_;
};

}  // namespace openarm_recycling::data_make
