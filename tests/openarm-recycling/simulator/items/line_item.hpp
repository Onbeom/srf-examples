#pragma once
// 벨트에 나온 물건 하나와 그것이 끝난 자리
#include <string>

#include "items/item.hpp"

namespace openarm_recycling {

struct LineItem {
  std::string name;  // 월드에서의 이름
  Item item;
  bool pierced = false;  // 손끝이 무른 것의 겉을 뚫고 들었다: 진짜에서는 안 될 일이라 맞게 넣은 것으로 안 센다
  std::string ended;  // 들어간 통의 이름 · "floor". 비면 아직 벨트 위 (또는 손 안)
};

}  // namespace openarm_recycling
