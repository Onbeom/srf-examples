// 늦게 따라가는 팔의 늦음을 그 움직임에서 잰다. 서 있는 동안에는 바뀌지 않는다
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "engine/picking/follow_lag.hpp"

using openarm_recycling::FollowLag;

namespace {
void check(bool ok, const char* what) {
  if (!ok) std::fprintf(stderr, "failed: %s\n", what), std::exit(1);
}
}  // namespace

int main() {
  constexpr double kLate = 0.12;
  const auto path = [](double t) { return srf_manipulation::Joints{std::sin(t), 0.5 * std::cos(t)}; };
  FollowLag lag(0.05);
  double t = 0.0;
  for (; t < 20.0; t += 0.1) {
    const auto told = path(t), is = path(t - kLate);
    lag.update(t, told, {told[0] - is[0], told[1] - is[1]});
  }
  check(std::abs(lag.seconds() - kLate) < 0.01, "the lag of the arm, not the guess");
  const double before = lag.seconds();
  for (const double end = t + 10.0; t < end; t += 0.1) lag.update(t, path(20.0), {0.05, 0.0});  // 물건을 들고 서 있다: 더 처졌을 뿐이다
  check(std::abs(lag.seconds() - before) < 0.01, "an arm that stands does not change it");
  std::puts("ok");
}
