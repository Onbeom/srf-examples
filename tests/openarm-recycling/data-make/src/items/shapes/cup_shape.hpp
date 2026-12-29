#pragma once
// 종이컵 · 플라스틱 컵을 지어낸다 (집지 않는 것)
#include <string>

#include "items/item_maker.hpp"
#include "prints/print_source.hpp"

namespace openarm_recycling::data_make {

class CupShape : public ItemMaker {
 public:
  // crushed: 찌그러진 것의 몫 · values: 설정의 items/shapes/cup · crush: items/shapes/crush
  CupShape(std::string kind, double crushed, const srf_engine::Json& values, const srf_engine::Json& crush, PrintSource& prints);
  [[nodiscard]] Item make(Dice& dice) const override;

 private:
  std::string kind_;
  double crushed_;
  srf_engine::Json values_, crush_;
  PrintSource& prints_;
};

}  // namespace openarm_recycling::data_make
