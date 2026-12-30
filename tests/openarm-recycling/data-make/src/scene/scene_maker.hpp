#pragma once
// 장면 하나를 고른다: 벨트 줄의 월드에서 재질을 흔들고, 로봇의 건너편에 벽과 물건을 세우고, 물건을 벨트 위로 떨어뜨려 물리로 자리 잡게 한다
#include <map>
#include <string>

#include "items/item_shop.hpp"
#include "scene/settled_belt.hpp"
#include "scene/stance.hpp"
#include "srf_simulator/render/scene_renderer.hpp"
#include "world/line_world.hpp"

namespace openarm_recycling::data_make {

class SceneMaker {
 public:
  SceneMaker(const srf_engine::Json& config, const std::string& file, LineWorld line, const ItemShop& shop, const srf_simulator::Paths& paths, double top);  // config: file (data.yaml) 의 값 · top: 벨트의 윗면 (m). shop 이 이것보다 오래 산다

  [[nodiscard]] SettledBelt make(const srf_simulator::render::Pose& robot, const Stance& stance, Dice& dice) const;  // robot: 이 장면을 보는 로봇이 선 자리

 private:
  void repaint(srf_simulator::WorldConfig& world, const srf_engine::Json& surfaces, const std::string& textures, Dice& dice) const;
  void furnish(srf_simulator::WorldConfig& world, double far, Dice& dice) const;  // far: 로봇의 건너편이 +y (1) 인가 −y (−1) 인가
  std::map<std::string, Item> drop(srf_simulator::WorldConfig& world, double center, double wide, Dice& dice) const;  // center: 떨어뜨릴 자리의 가운데 (벨트를 따라) · wide: 벨트의 폭의 배율

  srf_engine::Json config_;
  std::string file_;
  LineWorld line_;
  const ItemShop& shop_;
  srf_simulator::Paths paths_;
  double top_;
};

}  // namespace openarm_recycling::data_make
