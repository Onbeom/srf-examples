#pragma once

// 걷는 사람: 웨이포인트를 차례로 따라 걸으며 손으로 든 흔들림을 섞는다 (몸 좌표 속도 명령 하나를 낸다).
//   한 걸음 (step): 지금 자리 (진실) → Twist.  웨이포인트에 반경 안으로 들어가면 다음으로, 끝나면 처음으로 돈다 (loop) 또는 멈춘다.
//   손 흔들림: 걸음 (약 1.8 Hz) 에 맞춘 위아래 · 옆 · 고개 (yaw) 떨림 + 느린 방향 흔들림. 속도는 조금씩 바뀐다. 시각 · 값은 seed 로 같다.
#include <algorithm>
#include <cmath>
#include <vector>

#include "srf_engine/msgs.hpp"

namespace walk {

struct Point {
  double x, y;
};

struct Sway {
  double bob = 0.06;      // 위아래 (m/s)
  double sidestep = 0.08; // 옆 (m/s)
  double shake = 0.25;    // yaw 떨림 (rad/s)
  double drift = 0.12;    // 느린 방향 흔들림 (rad/s)
};

class Walker {
 public:
  // delay: 시작하고 이 시간 (s) 은 서서 센서를 켠다 (사람이 켜고 들기까지 — SLAM 이 첫 지도를 잡을 틈)
  Walker(std::vector<Point> route, double speed, bool loop, double delay = 0.0, Sway sway = {})
      : route_(std::move(route)), speed_(speed), loop_(loop), delay_(delay), sway_(sway) {}

  [[nodiscard]] bool done() const { return done_; }
  [[nodiscard]] std::size_t target() const { return index_; }

  // x, y, yaw = 진실 자세, t = 시뮬레이션 시각 (s)
  [[nodiscard]] srf_engine::msgs::Twist step(double x, double y, double yaw, double t) {
    srf_engine::msgs::Twist twist;
    if (done_ || route_.empty() || t < delay_) return twist;
    const Point goal = route_[index_];
    double dx = goal.x - x, dy = goal.y - y;
    double distance = std::hypot(dx, dy);
    if (distance < kReach) {
      ++index_;
      if (index_ >= route_.size()) {
        if (!loop_) {
          done_ = true;
          return twist;
        }
        index_ = 0;
        ++laps_;
      }
      dx = route_[index_].x - x, dy = route_[index_].y - y, distance = std::hypot(dx, dy);
    }
    const double heading_error = wrap(std::atan2(dy, dx) - yaw);
    // 앞을 보면서 걷는다: 방향이 크게 틀렸으면 제자리에서 돈다 (사람이 문 앞에서 몸을 돌리는 것)
    const double facing = std::max(0.0, 1.0 - std::abs(heading_error) / 0.9);
    const double slow = std::min(1.0, distance / 0.8);  // 웨이포인트 앞에서 줄인다
    const double pace = speed_ * (0.85 + 0.15 * std::sin(2 * kPi * 0.13 * t)) * facing * (0.4 + 0.6 * slow);
    const double step_phase = 2 * kPi * 1.8 * t;
    twist.linear.x = pace;
    twist.linear.y = sway_.sidestep * std::sin(step_phase * 0.5) * (pace > 0.05 ? 1.0 : 0.0);
    twist.linear.z = sway_.bob * std::sin(step_phase);
    twist.angular.z = std::clamp(2.0 * heading_error, -1.2, 1.2) + sway_.shake * std::sin(step_phase * 0.5 + 1.3) + sway_.drift * std::sin(2 * kPi * 0.21 * t);
    return twist;
  }

  [[nodiscard]] int laps() const { return laps_; }

 private:
  static constexpr double kPi = 3.14159265358979323846;
  static constexpr double kReach = 0.45;
  static double wrap(double a) { return std::atan2(std::sin(a), std::cos(a)); }

  std::vector<Point> route_;
  double speed_;
  bool loop_;
  double delay_;
  Sway sway_;
  std::size_t index_ = 0;
  int laps_ = 0;
  bool done_ = false;
};

// office 월드의 한 바퀴 (책상 · 기둥 · 문을 피한 길): 열린 사무 공간 → 복도 → 회의실 둘 → 북쪽 방들을 안쪽 문으로 이어 → 복도 → 열린 사무 공간 (출발 자리로 돌아와 루프가 닫힌다)
inline std::vector<Point> office_route() {
  return {{4.5, 0.7},   {9.0, 1.0},   {9.0, 5.8},   {10.0, 6.3},  {10.0, 8.0},  {17.0, 8.0},  {17.0, 6.2},  {17.5, 4.5},  {12.5, 4.5},  {12.5, 1.0},  {17.8, 1.0},
          {17.8, 4.5},  {17.0, 6.2},  {17.0, 8.0},  {24.0, 8.0},  {24.0, 6.0},  {26.8, 5.0},  {26.8, 1.0},  {21.5, 1.0},  {21.5, 5.0},  {24.0, 6.0},  {24.0, 8.0},
          {25.0, 10.2}, {25.0, 11.0}, {21.0, 11.0}, {17.0, 11.0}, {13.0, 11.0}, {9.5, 11.0},  {6.0, 11.0},  {3.0, 11.0},  {3.0, 9.8},   {3.0, 8.0},   {3.0, 6.2},
          {1.0, 5.6},   {0.8, 3.7},   {0.5, 0.8},   {0.3, 0.3}};
}

}  // namespace walk
