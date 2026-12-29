#pragma once
// 음료 캔을 지어낸다: 지름 · 높이 · 목 · 바닥 · 뚜껑 · 따개가 저마다 다르다
#include <string>

#include "items/item_maker.hpp"
#include "prints/print_source.hpp"

namespace openarm_recycling::data_make {

class CanShape : public ItemMaker {
 public:
  // crushed: 찌그러진 것의 몫 · values: 설정의 items/shapes/can · crush: items/shapes/crush
  CanShape(std::string kind, double crushed, const srf_engine::Json& values, const srf_engine::Json& crush, PrintSource& prints);
  [[nodiscard]] Item make(Dice& dice) const override;

 private:
  std::string kind_;
  double crushed_;
  srf_engine::Json values_, crush_;
  PrintSource& prints_;
};

}  // namespace openarm_recycling::data_make
