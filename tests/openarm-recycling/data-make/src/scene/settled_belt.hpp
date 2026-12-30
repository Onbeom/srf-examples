#pragma once
// 물건이 벨트 위에 자리 잡은 세상
#include <map>
#include <memory>
#include <string>

#include "items/item.hpp"
#include "srf_simulator/world.hpp"

namespace openarm_recycling::data_make {

struct SettledBelt {
  std::unique_ptr<srf_simulator::World> world;  // 로봇은 없다: 자세를 고르며 여러 번 그린다
  std::map<std::string, Item> items;             // 월드에서의 이름 → 물건
  double speed = 0.0;                            // m/s: 벨트가 찍는 동안 흐르는 빠르기. 자리 잡을 때는 서 있었다
};

}  // namespace openarm_recycling::data_make
