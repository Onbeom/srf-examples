#include "items/shapes/gather.hpp"

#include <algorithm>
#include <cmath>

namespace openarm_recycling {

namespace {
constexpr double kUnit = 0.02;  // m: 주름의 자리를 재는 자 (금의 수 2 – 5 가 길이 6 – 2.5 cm 의 주름이 된다)
}

Gather::Gather(const srf_engine::Json& values, double wide, Dice& dice) : up_(values["folds"], dice), aside_(values["folds"], dice), way_(dice.angle()) {
  const bool balled = dice.chance(values["balled"]);
  along_ = dice.range(values[balled ? "ball" : "half"]);
  across_ = balled ? dice.range(values["ball"]) : dice.range(along_, 1.0);  // 반쯤 구긴 것은 한쪽으로 더 모인다
  const double left = std::sqrt(along_ * across_), folds = values["folds"].as_array().at(1).as_double(), wave = 2.0 * 3.14159265 * kUnit / folds;
  high_ = std::min(wave / 4.0 * std::sqrt(1.0 / (left * left) - 1.0), wide * left / 4.0);  // 물결 하나의 비탈이 줄어든 길이를 채운다. 작은 봉지는 제 폭의 반보다 높이 솟지 않는다
}

srf_simulator::Vec3f Gather::operator()(srf_simulator::Vec3f p) const {
  const double u = p[0] / kUnit, v = p[1] / kUnit, c = std::cos(way_), s = std::sin(way_);
  const double a = (c * p[0] + s * p[1]) * along_ + 0.3 * high_ * aside_(u, v), b = (c * p[1] - s * p[0]) * across_ + 0.3 * high_ * aside_(v, u);
  return {static_cast<float>(c * a - s * b), static_cast<float>(s * a + c * b), static_cast<float>(p[2] + high_ * up_(u, v))};
}

}  // namespace openarm_recycling
