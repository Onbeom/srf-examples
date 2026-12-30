#pragma once
// 설정의 look 에서 겉을 뽑는다: colors (없으면 아무 색) · vary 어둡게 흔드는 폭 · printed 겉그림의 몫 · page 글이 적힌 종이의 몫 · textures · texture_size · gloss · roughness · metallic · opacity
#include "items/shapes/coat.hpp"
#include "prints/print_source.hpp"
#include "srf_engine/util/json.hpp"

namespace openarm_recycling {

class Look {
 public:
  Look(const srf_engine::Json& values, PrintSource& prints) : values_(values), prints_(prints) {}
  [[nodiscard]] Coat next(Dice& dice) const;

 private:
  const srf_engine::Json& values_;
  PrintSource& prints_;
};

}  // namespace openarm_recycling
