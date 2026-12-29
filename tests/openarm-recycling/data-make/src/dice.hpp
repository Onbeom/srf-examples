#pragma once
// 씨 하나에서 나오는 주사위. 설정의 [작게, 크게] 를 그대로 받는다
#include <array>
#include <cmath>
#include <random>
#include <string>

#include "srf_engine/util/json.hpp"

namespace openarm_recycling::data_make {

class Dice {
 public:
  explicit Dice(std::uint32_t seed) : rng_(seed) {}
  double range(double lo, double hi) { return lo + (hi - lo) * (static_cast<double>(rng_()) / 4294967296.0); }  // std 의 분포는 컴파일러마다 값이 다르다
  double range(const srf_engine::Json& pair) { return range(pair.as_array().at(0).as_double(), pair.as_array().at(1).as_double()); }
  bool chance(double p) { return range(0.0, 1.0) < p; }
  bool chance(const srf_engine::Json& p) { return chance(p.as_double()); }
  std::size_t index(std::size_t size) { return static_cast<std::size_t>(rng_()) % size; }
  int count(const srf_engine::Json& pair) { return static_cast<int>(std::floor(range(pair.as_array().at(0).as_double(), pair.as_array().at(1).as_double() + 1.0))); }
  std::string pick(const srf_engine::Json& names) { return names.as_array().at(index(names.as_array().size())).as_string(); }
  std::array<double, 3> color(double lo, double hi) { return {range(lo, hi), range(lo, hi), range(lo, hi)}; }
  double angle() { return range(-3.14159265358979, 3.14159265358979); }

 private:
  std::mt19937 rng_;
};

}  // namespace openarm_recycling::data_make
