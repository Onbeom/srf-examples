#pragma once
// 구김: 여러 쪽으로 접힌 금을 겹친 높이. 금은 둥글지 않고 뾰족하다
#include <vector>

#include "dice.hpp"
#include "srf_simulator/mesh/mesh.hpp"

namespace openarm_recycling {

class Wrinkles {
 public:
  Wrinkles(const srf_engine::Json& folds, Dice& dice);         // folds: 물건 하나에 접힌 금의 수 [작게, 크게]
  double operator()(double x, double y, double z = 0.0) const;  // 자리는 물건의 반폭이 1. 답은 거의 −1 … 1

 private:
  struct Fold {
    srf_simulator::Vec3f way;  // 금에 곧은 쪽 x 잦기
    double phase, share;
  };
  std::vector<Fold> folds_;
};

}  // namespace openarm_recycling
