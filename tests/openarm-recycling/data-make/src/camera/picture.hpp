#pragma once
// 찍은 그림과 거기 보이는 것들
#include <cstdint>
#include <vector>

#include "camera/seen.hpp"

namespace openarm_recycling::data_make {

struct Picture {
  int width = 0, height = 0;
  std::vector<std::uint8_t> rgb;  // 로봇이 너무 가려 쓸모없으면 비어 있다
  std::vector<Seen> seen;
  std::vector<std::uint8_t> mask;  // 화소마다 seen 의 몇 번째인가 + 1, 0 = 물건이 아니다
};

}  // namespace openarm_recycling::data_make
