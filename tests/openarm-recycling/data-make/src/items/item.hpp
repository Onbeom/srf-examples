#pragma once
// 벨트에 놓을 물건 하나
#include <string>

#include "srf_simulator/config/object_config.hpp"

namespace openarm_recycling::data_make {

struct Item {
  std::string kind;     // can · pet · other: 검출기의 종류
  std::string variant;  // 물건 파일의 이름
  bool crushed = false;
  double height = 0.0, radius = 0.0;  // 부딪히는 모양의 높이와 반폭 (m)
  srf_simulator::ObjectConfig config;
};

}  // namespace openarm_recycling::data_make
