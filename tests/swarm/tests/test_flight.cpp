// 떼의 계획: 짝짓기가 가장 짧은 것인가, 가는 길에서 부딪히지 않는가, 어디서 셈해도 같은가, 잘못된 명령을 거절하는가
#include <algorithm>
#include <cmath>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string>

#include "engine/flight.hpp"
#include "simulator/hardwares/simulated_light.hpp"
#include "test_framework.hpp"

using namespace swarm;
using srf_engine::Json;

namespace {
double squared(const Vec3& a, const Vec3& b) { return std::pow(a[0] - b[0], 2) + std::pow(a[1] - b[1], 2) + std::pow(a[2] - b[2], 2); }
std::vector<Vec3> scattered(std::mt19937& random, std::size_t n, double size) {  // 서로 kSpacing 넘게 떨어진 점들
  std::uniform_real_distribution<double> at(-size, size);
  std::vector<Vec3> out;
  while (out.size() < n) {
    const Vec3 p{at(random), at(random), 6.0 + at(random)};
    if (std::all_of(out.begin(), out.end(), [&](const Vec3& q) { return squared(p, q) > kSpacing * kSpacing; })) out.push_back(p);
  }
  return out;
}
Plan plan(std::mt19937& random, std::size_t n, std::size_t scenes, bool loop) {
  Plan out;
  out.id = "a", out.leader = "l", out.start = 100.0, out.loop = loop, out.from = scattered(random, n, 4.0);
  for (std::size_t i = 0; i < n; ++i) out.units.push_back("drone" + std::to_string(i));
  for (std::size_t i = 0; i < scenes; ++i) out.scenes.push_back({scattered(random, n, 4.0), {}, 1.0});
  return out;
}
bool refused(const std::string& text) {
  try { (void)Plan::from_json(*Json::parse(text), true); } catch (const std::invalid_argument&) { return true; }
  return false;
}
}  // namespace

SRF_TEST(assign_is_the_shortest) {
  std::mt19937 random(1);
  for (int round = 0; round < 50; ++round) {
    const auto a = scattered(random, 6, 3.0), b = scattered(random, 6, 3.0);
    const auto cost = [&](const std::vector<int>& to) { double sum = 0; for (std::size_t i = 0; i < 6; ++i) sum += squared(a[i], b[static_cast<std::size_t>(to[i])]); return sum; };
    std::vector<int> any(6);
    std::iota(any.begin(), any.end(), 0);
    double least = 1e9;
    do least = std::min(least, cost(any)); while (std::next_permutation(any.begin(), any.end()));
    CHECK(std::abs(cost(assign(a, b)) - least) < 1e-9);
  }
}

SRF_TEST(no_two_drones_meet_on_the_way) {
  std::mt19937 random(2);
  double nearest = 1e9;
  for (int round = 0; round < 10; ++round) {
    Flight flight(plan(random, 48, 4, true));
    for (double t = 100.0; t < 160.0; t += 0.05) {
      std::vector<Vec3> at;
      for (std::size_t i = 0; i < 48; ++i) at.push_back(flight.at(i, t).at);
      for (std::size_t i = 0; i < 48; ++i)
        for (std::size_t j = 0; j < i; ++j) nearest = std::min(nearest, std::sqrt(squared(at[i], at[j])));
    }
  }
  CHECK(nearest > kSpacing / std::sqrt(2.0) - 1e-6);  // CAPT: 시작 · 끝의 거리 / √2
}

SRF_TEST(a_plan_that_came_late_as_text_says_the_same) {
  std::mt19937 random(3);
  const Plan first = Plan::from_json(*Json::parse(plan(random, 24, 5, true).to_json().dump()), false);
  Flight here(first), there(Plan::from_json(*Json::parse(first.to_json().dump()), false));
  for (double t = 100.0; t < 400.0; t += 0.1) (void)here.at(0, t);
  for (std::size_t i = 0; i < 24; ++i) CHECK(here.at(i, 400.0).at == there.at(i, 400.0).at);  // 여러 바퀴 뒤에 처음 들은 조장
}

SRF_TEST(a_paused_plan_goes_on_where_it_stopped) {
  std::mt19937 random(4);
  Plan first = plan(random, 12, 3, false), stopped = first;
  stopped.paused = 103.0;
  Plan resumed = first;
  resumed.start += 50.0;
  Flight a(first), b(stopped), c(resumed);
  const auto at = a.at(3, 103.0).at;
  CHECK(b.at(3, 140.0).at == at && std::sqrt(squared(c.at(3, 153.0).at, at)) < 1e-9);
  resumed.revision = 1;
  CHECK(resumed.newer_than(stopped) && !stopped.newer_than(resumed));
}

SRF_TEST(a_preview_says_what_will_be_flown) {
  std::mt19937 random(5);
  const Plan show = plan(random, 24, 3, true);
  const Preview seen = preview(show);
  Flight real(show);
  CHECK_EQ(seen.legs.size(), 4U);  // 되돌아가는 길까지
  for (std::size_t k = 0; k < seen.tracks.size() - 2; ++k)
    for (std::size_t i = 0; i < 24; ++i) CHECK(std::sqrt(squared(seen.tracks[k][i], real.at(i, 100.0 + static_cast<double>(k) * seen.step).at)) < 1e-6);
  for (const double fast : seen.fastest) CHECK(fast <= show.speed + 1e-6);
}

SRF_TEST(wrong_orders_are_refused) {
  const std::string units = R"("id":"a","units":["d1","d2"],)";
  CHECK(!refused("{" + units + R"("scenes":[{"points":[[0,0,1],[1,0,1]],"colors":[[1,0,0],[0,0,1]]}]})"));
  CHECK(refused("{" + units + R"("scenes":[]})"));
  CHECK(refused("{" + units + R"("scenes":[{"points":[[0,0,1]]}]})"));                       // 점이 모자란다
  CHECK(refused("{" + units + R"("scenes":[{"points":[[0,0,1],[0.3,0,1]]}]})"));             // 너무 가깝다
  CHECK(refused("{" + units + R"("scenes":[{"points":[[0,0,1],[1,0,-1]]}]})"));              // 땅속
  CHECK(refused("{" + units + R"("scenes":[{"points":[[0,0,1],["x",0,1]]}]})"));
  CHECK(refused("{" + units + R"("speed":99,"scenes":[{"points":[[0,0,1],[1,0,1]]}]})"));
  CHECK(refused(R"({"id":"a","units":["d1","d1"],"scenes":[{"points":[[0,0,1],[1,0,1]]}]})"));  // 같은 드론 둘
  CHECK(!refused("{" + units + R"("freeze":true})"));  // 급히 멈추기: 장면 없이
  CHECK(refused(R"([1])"));
  const auto starts = [&](const char* from) {  // GPS 가 땅보다 조금 아래라고 해도 뜰 수 있어야 한다
    try { return Plan::from_json(*Json::parse("{" + units + R"("leader":"l","start":1,"revision":0,"paused":0,"speed":1,"scenes":[{"points":[[0,0,1],[1,0,1]]}],"from":)" + from + "}"), false).from.size() == 2; }
    catch (const std::invalid_argument&) { return false; }
  };
  CHECK(starts("[[0,0,-0.02],[1,0,0]]") && !starts("[[0,0,-9],[1,0,0]]"));
}

SRF_TEST(the_light_says_what_it_gives_not_what_it_was_told) {
  SimulatedLight good, broken(true);
  CHECK(!good.color());  // 아직 붙지 않았다: 모른다
  good.start(), broken.start();
  good.set_color({1.0, 0.5, 2.0}), broken.set_color({1.0, 0.5, 0.0});
  CHECK((*good.color())[0] == 1.0 && (*good.color())[1] == 128.0 / 255.0 && (*good.color())[2] == 1.0);  // 8 비트, 1 까지
  CHECK((*broken.color() == Vec3{}));
  good.disconnect();
  CHECK(!good.color());
}
