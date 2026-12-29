#include "items/shapes/wrinkles.hpp"

#include <cmath>

namespace openarm_recycling {

Wrinkles::Wrinkles(const srf_engine::Json& folds, Dice& dice) {
  const double most = dice.range(folds);
  double total = 0.0;
  for (int i = 0; i < 9; ++i) {
    const double often = 1.2 + (most - 1.2) * i / 8.0, z = dice.range(-1.0, 1.0), a = dice.angle(), r = std::sqrt(1.0 - z * z), share = 1.0 / std::pow(often, 0.5);
    folds_.push_back({{often * r * std::cos(a), often * r * std::sin(a), often * z}, dice.angle(), share}), total += share;
  }
  for (auto& fold : folds_) fold.share *= 2.2 / total;  // 금 아홉이 서로 지워 합은 거의 늘 1 안이다
}

double Wrinkles::operator()(double x, double y, double z) const {
  double out = 0.0;
  for (const auto& fold : folds_) out += fold.share * 2.0 / 3.14159265358979 * std::asin(std::sin(fold.way[0] * x + fold.way[1] * y + fold.way[2] * z + fold.phase));
  return out;
}

}  // namespace openarm_recycling
