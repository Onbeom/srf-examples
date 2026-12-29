#pragma once
#include "scene/thing.hpp"

namespace openarm_recycling::data_make {

struct Seen {  // 그림에 보이는 물건 하나
  const Thing* thing = nullptr;
  int x0 = 0, y0 = 0, x1 = 0, y1 = 0;  // 보이는 화소를 두른 상자 (x1 · y1 은 그 다음 화소)
  int pixels = 0, whole = 0;           // 보이는 화소 · 가리는 것도 화면의 끝도 없을 때의 화소
  bool cut = false;                    // 화면 끝에 닿았다
};

}  // namespace openarm_recycling::data_make
