#pragma once
// 부딪히는 모양이 하나뿐인 물건을 아래의 몸통과 위의 좁은 목으로 나눈다. 어디서 나누나는 그려진 메시가 정한다: 메시를 다 담는 두 부품 가운데 부피가 가장 작은 것
#include "items/item.hpp"

namespace openarm_recycling {

class NeckFit {
 public:
  static constexpr const char* kPart = "neck";  // 목의 부품 이름
  static bool add(Item& item);  // 몸통의 굵기 · 물건의 키와 무게는 그대로다. 좁아지는 데가 없거나 부품이 이미 여럿이면 false
};

}  // namespace openarm_recycling
