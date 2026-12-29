#pragma once
// 장면 하나: 벨트 · 통 · 바닥 (월드 파일) 의 재질을 흔들고, 물건을 벨트 위로 떨어뜨려 물리로 자리 잡게 한 것
#include <memory>
#include <string>
#include <vector>

#include "items.hpp"
#include "srf_simulator/config/world_config.hpp"
#include "srf_simulator/render/scene_renderer.hpp"
#include "srf_simulator/world.hpp"

namespace openarm_recycling::data_make {

struct Thing {  // 자리 잡은 물건의 정답
  int id = -1;  // 그림의 번호 버퍼에서
  std::string kind, variant;
  bool crushed = false;
  srf_simulator::render::Vec3 center, axis;  // 가운데 · 긴 축 (밑 → 위)
  double height = 0.0, radius = 0.0;
  [[nodiscard]] bool lying() const { return std::abs(axis.z) < 0.7; }
};

class BeltScene {
 public:
  BeltScene(const srf_engine::Json& config, const srf_simulator::WorldConfig& base, const ItemShop& shop, const srf_simulator::Paths& paths, double center, double raise, Dice& dice);  // center: 물건을 떨어뜨릴 자리의 가운데 (벨트를 따라) · raise: 받침대를 이만큼 높인다

  [[nodiscard]] const std::vector<Thing>& things() const { return things_; }
  [[nodiscard]] const std::vector<srf_simulator::render::Instance>& instances() const { return instances_; }
  [[nodiscard]] std::vector<srf_simulator::render::Instance> shifted(double x) const;  // 벨트와 그 위의 것만 x 만큼 흐른 장면
  [[nodiscard]] double speed() const { return speed_; }  // 벨트 (m/s)

 private:
  void repaint(srf_simulator::WorldConfig& world, const srf_engine::Json& surfaces, const std::string& textures, Dice& dice) const;
  void furnish(srf_simulator::WorldConfig& world, const srf_engine::Json& backdrop, const srf_simulator::Paths& paths, Dice& dice) const;
  static std::vector<Item> drop(srf_simulator::WorldConfig& world, const srf_engine::Json& config, const ItemShop& shop, double center, Dice& dice);

  std::unique_ptr<srf_simulator::World> world_;
  std::vector<Thing> things_;
  std::vector<srf_simulator::render::Instance> instances_;
  std::vector<bool> flows_;  // instances_ 마다: 벨트와 같이 흐르나
  double speed_ = 0.0;
};

}  // namespace openarm_recycling::data_make
