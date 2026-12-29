#pragma once
// 페트병을 지어낸다: 둥근 · 네모난 · 골이 진 몸, 허리, 어깨, 목, 뚜껑, 라벨이 저마다 다르다
#include <string>

#include "items/item_maker.hpp"
#include "prints/print_source.hpp"

namespace openarm_recycling::data_make {

class BottleShape : public ItemMaker {
 public:
  // crushed: 찌그러진 것의 몫 · values: 설정의 items/shapes/bottle · crush: items/shapes/crush
  BottleShape(std::string kind, double crushed, const srf_engine::Json& values, const srf_engine::Json& crush, PrintSource& prints);
  [[nodiscard]] Item make(Dice& dice) const override;

 private:
  std::string kind_;
  double crushed_;
  srf_engine::Json values_, crush_;
  PrintSource& prints_;
};

}  // namespace openarm_recycling::data_make
