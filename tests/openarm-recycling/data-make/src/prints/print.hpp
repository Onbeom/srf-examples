#pragma once
// 겉그림 한 장: 물건을 한 바퀴 감는 PNG 와 그 재질
#include <array>
#include <optional>
#include <string>

namespace openarm_recycling::data_make {

struct Print {
  std::string path;
  std::array<double, 3> color{0.8, 0.8, 0.8};  // 바탕색: 그림이 닿지 않는 목 · 바닥을 같은 색으로 칠할 때
  std::optional<double> gloss, roughness, metallic;  // 비우면 물건의 것 그대로
};

}  // namespace openarm_recycling::data_make
