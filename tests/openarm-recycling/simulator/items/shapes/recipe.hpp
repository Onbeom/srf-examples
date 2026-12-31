#pragma once
// 지어낼 물건 하나의 주문서: 무엇이라 부르고, 어떤 값으로, 어떤 겉그림으로
#include <string>

#include "prints/print_source.hpp"
#include "srf_engine/util/json.hpp"

namespace openarm_recycling {

struct Recipe {
  std::string kind, name;          // 검출기의 종류 · 설정의 items/shapes 에서의 이름 (정답의 item)
  srf_engine::Json values, crush, crumple;  // items/shapes/<이름> · 찌그러뜨리는 값 (그 안의 crush, 없으면 items/shapes 의 crush) · 무른 판을 구기는 값 (items/shapes 의 crumple)
  PrintSource& prints;
};

}  // namespace openarm_recycling
