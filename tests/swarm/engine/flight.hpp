#pragma once
// 떼의 비행 계획. 명령 하나 = 장면 (점마다 드론 하나) 의 목록: 이동 · 순찰 · 대형 · 그림 · 쇼가 모두 이것이다.
//   장면이 바뀔 때는 모두 같이 떠나 같이 닿고 곧게 간다. 누가 어느 점으로 갈지는 간 거리의 제곱의 합이 가장 작게 고른다:
//   그러면 시작 · 끝 점들이 서로 2√2 R 보다 떨어져 있을 때 가는 길에서도 부딪히지 않는다 (Turpin · Michael · Kumar, CAPT)
//   같은 계획이면 어느 App 에서 셈해도 같은 답이다 — 그래서 조장이 바뀌어도 하던 것을 이어 간다
#include <array>
#include <string>
#include <vector>

#include "srf_engine/util/json.hpp"

namespace swarm {

using Vec3 = std::array<double, 3>;

inline constexpr double kSpacing = 0.6;  // m: 한 장면의 점들은 이만큼 떨어져 있어야 한다 (드론 반지름 0.16 의 2√2 배 = 0.45 + 따라가는 오차)

struct Scene {
  std::vector<Vec3> points;  // 세계 좌표 (m)
  std::vector<Vec3> colors;  // 점마다 불빛 0 ~ 1. 비면 조장의 색
  double hold = 0.0;         // s: 닿은 뒤 머무는 시간
};

struct Plan {
  std::string id;      // 명령마다 하나 (보낸 쪽이 짓는다)
  std::string leader;  // 이 판을 만든 조장
  int revision = 0;    // 멈추고 이어 할 때마다 1 씩: 큰 것이 새 판이다
  double paused = 0.0;  // 멈춘 때 (벽시계). 0 = 가고 있다
  bool waiting = false;              // 멈춘 까닭: 사람이 아니라, 소식이 끊기거나 자리에서 벗어난 드론을 기다린다. 다 오면 조장이 잇는다
  std::vector<std::string> without;  // 기다리지 않기로 한 드론 (사람이 이어 하라고 한 것): 그 자리에 둔다
  double start = 0.0;  // s, 벽시계 (1970 년부터)
  std::vector<std::string> units;
  std::vector<Vec3> from;  // 시작할 때의 자리
  std::vector<Scene> scenes;
  bool loop = false;  // 끝나면 첫 장면부터 다시
  bool keep = false;  // i 번째 드론이 i 번째 점으로 (모양 그대로 옮길 때)
  double speed = 1.0;  // m/s: 가장 멀리 가는 드론의 가장 빠를 때
  bool freeze = false;  // 지금 있는 자리에 선다 (급히 멈출 때): 장면이 없고, 서로 가까워도 거절하지 않는다

  // 명령 (id · units · scenes · loop · keep · speed) 과 계획 (+ leader · start · from) 은 같은 꼴이다. 잘못된 것은 까닭을 적은 std::invalid_argument
  static Plan from_json(const srf_engine::Json& json, bool order);
  [[nodiscard]] srf_engine::Json to_json() const;
  [[nodiscard]] bool newer_than(const Plan& other) const { return revision != other.revision ? revision > other.revision : leader < other.leader; }  // 같은 id 의 두 판: 조장마다 같은 것을 고르게
};

// 비용 (a[i] → b[j] 거리의 제곱) 의 합이 가장 작은 짝. 돌려주는 것: i 가 갈 j
[[nodiscard]] std::vector<int> assign(const std::vector<Vec3>& a, const std::vector<Vec3>& b);

// 계획을 시간으로 푼 것
class Flight {
 public:
  explicit Flight(Plan plan);
  struct Sample {
    Vec3 at{};
    std::array<double, 4> color{};  // r g b, 넷째 = 1 이면 색이 있다
  };
  [[nodiscard]] Sample at(std::size_t unit, double time);  // 시간은 거꾸로 가지 않는다
  [[nodiscard]] const Plan& plan() const { return plan_; }
  struct Leg {
    std::size_t scene;
    double depart, arrive, leave;
  };
  [[nodiscard]] Leg leg() const { return {scene_, depart_, arrive_, leave_}; }

 private:
  void next();
  Plan plan_;
  std::size_t scene_ = 0;                 // 지금 가는 (머무는) 장면
  double depart_ = 0.0, arrive_ = 0.0, leave_ = 0.0;
  std::vector<Vec3> a_, b_;
  std::vector<std::array<double, 4>> color_a_, color_b_;
};

// 날려 보기 전에 계산으로 날려 본 것 (한 바퀴): 조종 화면의 시간표 · 유령 · 안전 숫자
struct Preview {
  double step = 0.25, duration = 0.0;
  std::vector<Flight::Leg> legs;                  // 때는 시작부터
  std::vector<double> nearest, fastest;           // 걸음마다: 가장 가까운 두 드론 (m), 가장 빠른 드론 (m/s)
  std::vector<std::vector<Vec3>> tracks;          // [걸음][드론]
  [[nodiscard]] srf_engine::Json to_json() const;
};
[[nodiscard]] Preview preview(const Plan& plan);

}  // namespace swarm
