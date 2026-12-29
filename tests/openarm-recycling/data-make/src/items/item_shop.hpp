#pragma once
// 벨트에 놓을 물건을 만든다: 시뮬레이터의 물건 파일 하나를 골라 모양 · 크기 · 겉그림을 흔든다. 값은 설정의 items
#include <string>
#include <vector>

#include "dice.hpp"
#include "srf_simulator/config/object_config.hpp"

namespace openarm_recycling::data_make {

struct Item {
  std::string kind;     // can · pet · other: 검출기의 종류
  std::string variant;  // 물건 파일의 이름
  bool crushed = false;
  double height = 0.0, radius = 0.0;  // 부딪히는 모양의 높이와 반폭 (m)
  srf_simulator::ObjectConfig config;
};

class ItemShop {
 public:
  ItemShop(const srf_engine::Json& items, const std::string& file, const srf_simulator::Paths& paths);  // file: items 를 적은 설정 파일 (./ 의 기준)
  [[nodiscard]] Item make(Dice& dice) const;

 private:
  struct Kind {
    std::string name;
    double share = 0.0;
    srf_engine::Json values;
    std::vector<srf_simulator::ObjectConfig> whole, crushed;  // 파일 이름의 crushed 로 나눈다
  };
  void paint(const Kind& kind, Item& item, Dice& dice) const;
  static void reshape(Item& item, double x, double y, double z);

  std::string textures_;
  srf_engine::Json prints_;
  std::vector<Kind> kinds_;
};

}  // namespace openarm_recycling::data_make
