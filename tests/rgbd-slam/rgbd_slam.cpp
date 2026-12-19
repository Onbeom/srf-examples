// 걷는 사람 (simulator/walker.hpp) 의 확인: 웨이포인트를 차례로 지나고, 한 바퀴를 돌고, 속도 명령이 한계 안이다. 시뮬레이터 · 엔진 없이 점 하나를 적분한다.
#include <cmath>
#include <cstdio>

#include "test_framework.hpp"
#include "walker.hpp"


SRF_TEST(walker_follows_the_office_route_twice_at_walking_pace) {
  // 두 번 돌 때까지 몸 좌표 속도를 적분 (0.01 s 걸음): 몸은 명령을 그대로 따른다고 본다
  walk::Walker walker(walk::office_route(), 0.6, true);
  double x = 0.02, y = 0.02, yaw = 0.0, t = 0.0, max_speed = 0.0, max_turn = 0.0, travelled = 0.0;
  for (; t < 1200.0 && walker.laps() < 2; t += 0.01) {
    const auto command = walker.step(x, y, yaw, t);
    max_speed = std::max(max_speed, std::hypot(command.linear.x, command.linear.y));
    max_turn = std::max(max_turn, std::abs(command.angular.z));
    const double vx = command.linear.x * std::cos(yaw) - command.linear.y * std::sin(yaw), vy = command.linear.x * std::sin(yaw) + command.linear.y * std::cos(yaw);
    x += vx * 0.01, y += vy * 0.01, yaw += command.angular.z * 0.01;
    travelled += std::hypot(vx, vy) * 0.01;
  }
  std::printf("       두 바퀴: %.0f s · %.0f m 걸었다\n", t, travelled);
  CHECK(walker.laps() >= 2);
  CHECK(max_speed < 0.9);  // 사람 걸음 안
  CHECK(max_turn < 1.6);   // 손으로 돌릴 만한 빠르기
}

SRF_TEST(walker_stops_near_the_start_after_one_lap) {
  walk::Walker once(walk::office_route(), 0.6, false);
  double x = 0.02, y = 0.02, yaw = 0.0, t = 0.0;
  for (; t < 1200.0 && !once.done(); t += 0.01) {
    const auto command = once.step(x, y, yaw, t);
    x += (command.linear.x * std::cos(yaw) - command.linear.y * std::sin(yaw)) * 0.01, y += (command.linear.x * std::sin(yaw) + command.linear.y * std::cos(yaw)) * 0.01;
    yaw += command.angular.z * 0.01;
  }
  CHECK(once.done());
  CHECK(std::hypot(x - 0.3, y - 0.3) < 1.0);
}
