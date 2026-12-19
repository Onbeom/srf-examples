#pragma once

// rgbd-slam ws 의 월드 (office 가 기본, room · town 도 남겼다) (select 로 고른다 — 시뮬레이터의 --world). 광선 하나가 어디에 닿는지 (cast) 를 주고, 3D 라이다가 쓴다.
// 카메라 · 진실 화면은 같은 식으로 만든 메시 (world/scene_world) 를 그린다.
// town — 작은 마을 12 × 12 m (드론의 기본): 네거리 (폭 1.5 m 길 둘) 와 네 구역. 박공지붕 집 넷 (벽 1.0 ~ 1.2 m + 기와지붕), 빌딩 셋 (3.5 · 5 · 6 m, 창 무늬),
//   낮은 상가, 물탱크, 가로등, 둘레 울타리 (40 cm). 센서가 3 ~ 5 m 를 보므로 실제 마을을 1/5 쯤으로 줄인 크기다. 바닥은 거의 평평 (아스팔트 · 보도 · 잔디).
// room — 방 5 × 4 m (x -1 ~ 4, y -1.5 ~ 2.5). 바닥은 완만한 물결 (±2 cm) + 풀 언덕 (12 cm) + 경사로 (10 cm), 서쪽은 나무 마루 · 동쪽은 타일 · 러그 하나.
//   벽은 벽돌, 칸막이는 포스터 붙은 칠벽과 나무 살, 책장 · 나무 상자 · 줄무늬 기둥 · 드럼통 · 낮은 의자. 무늬는 전부 자리 (m) 로 정해지는 식이라 어디서 봐도 같다
//   (지도의 점 · 메시에 색이 제대로 실리는지 볼 수 있게).
//   로봇 바퀴는 평평한 바닥을 달린다 (srf-simulator 의 2D 주행) — 물결은 카메라에만 보이고, 언덕 · 경사로는 못 지나가는 장애물이다.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "srf_engine/math.hpp"
#include "srf_engine/msgs.hpp"

namespace scene {
using Color = std::array<double, 3>;

enum class Tex { Brick, Poster, Slats, Crate, Books, Curb, Stripes, Barrel, Stool, Windows, Plaster, RoofTile, Concrete, Hedge, Tank };

// 상자 (가운데 · 반폭 · 높이 0 ~ h) 와 원기둥. 높이가 라이다 평면 (13 cm) 아래면 라이다는 못 보고 카메라만 본다
struct Box {
  double x, y, hx, hy, h;
  Tex tex;
  double base = 0.0;  // 바닥 높이 — 0 보다 크면 떠 있다 (열기구 바구니). 떠 있는 것은 충돌 벽으로 넣지 않는다
};
struct Cylinder {
  double x, y, r, h;
  Tex tex;
};
// 박공지붕: 처마 (높이 base) 에서 마루 (base + rise) 까지. 마루는 x 방향으로 가운데 (y) 를 지난다. 박공 (양 끝 세모) 은 집 벽 무늬
struct Roof {
  double x, y, hx, hy, base, rise;
  Tex tex;
};
// 열기구: 공 (풍선, 가운데 z · 반지름 r) 과 그 아래 바구니 (boxes 에 base > 0 인 상자로 따로 넣는다)
struct Balloon {
  double x, y, z, r;
};
struct World {
  bool room = true;  // false = town · office
  bool office = false;  // 큰 사무실 (rgbd-slam 의 기본 월드)
  std::vector<Box> boxes;
  std::vector<Cylinder> cylinders;
  std::vector<Roof> roofs;
  std::vector<Balloon> balloons;
  double x0, x1, y0, y1;                         // 바닥을 그리는 범위
  double top;                                    // 가장 높은 곳 (세운 면 무늬가 덮는 높이)
  double ground_max;                             // 바닥 높이의 위 한계
  double ground_cell, ground_pixel, side_texel;  // 바닥 메시 격자 · 바닥 무늬 화소 · 세운 면 무늬 화소 (m)
  double drone_altitude;                         // 드론이 떠서 지키는 높이의 기본값
  double voxel;                                  // 3D 지도의 칸 (넓은 월드는 크게 — map_surface 메시지 하나가 4 MiB 를 넘지 않게)
};
inline World make_room() {
  World w;
  w.x0 = -3.0, w.x1 = 6.0, w.y0 = -3.5, w.y1 = 4.5, w.top = 0.55, w.ground_max = 0.14;
  w.ground_cell = 0.05, w.ground_pixel = 0.01, w.side_texel = 0.005, w.drone_altitude = 0.3, w.voxel = 0.02;
  w.boxes = {
    {1.5, -1.525, 2.55, 0.025, 0.50, Tex::Brick},  // 남 벽
    {1.5, 2.525, 2.55, 0.025, 0.50, Tex::Brick},   // 북 벽
    {-1.025, 0.5, 0.025, 2.0, 0.50, Tex::Brick},   // 서 벽
    {4.025, 0.5, 0.025, 2.0, 0.50, Tex::Brick},    // 동 벽
    {1.5, 1.65, 0.025, 0.85, 0.50, Tex::Poster},   // 칸막이: 북쪽에서 내려온다 (칠벽 + 포스터)
    {2.8, -0.75, 0.025, 0.75, 0.50, Tex::Slats},   // 칸막이: 남쪽에서 올라온다 (나무 살)
    {0.0, 2.35, 0.40, 0.15, 0.50, Tex::Books},     // 책장 (북 벽 앞)
    {3.6, 2.0, 0.20, 0.20, 0.40, Tex::Crate},      // 큰 나무 상자
    {1.2, -0.7, 0.15, 0.10, 0.10, Tex::Crate},     // 낮은 나무 상자 (카메라만)
    {3.4, 1.2, 0.03, 0.45, 0.07, Tex::Curb},       // 긴 턱 (카메라만)
  };
  w.cylinders = {
    {2.2, 0.9, 0.08, 0.50, Tex::Stripes},  // 줄무늬 기둥
    {3.5, -0.9, 0.15, 0.35, Tex::Barrel},  // 드럼통
    {0.6, -1.0, 0.12, 0.09, Tex::Stool},   // 낮은 의자 (카메라만)
  };
  return w;
}
inline World make_town() {
  World w;
  w.room = false;
  w.x0 = -7.0, w.x1 = 7.0, w.y0 = -7.0, w.y1 = 7.0, w.top = 6.0, w.ground_max = 0.01;
  w.ground_cell = 0.2, w.ground_pixel = 0.01, w.side_texel = 0.01, w.drone_altitude = 1.0, w.voxel = 0.05;
  w.boxes = {
      {0.0, 5.80, 5.85, 0.05, 0.40, Tex::Hedge},   // 둘레 울타리: 북 · 남 · 동 · 서
      {0.0, -5.80, 5.85, 0.05, 0.40, Tex::Hedge},
      {5.80, 0.0, 0.05, 5.75, 0.40, Tex::Hedge},
      {-5.80, 0.0, 0.05, 5.75, 0.40, Tex::Hedge},
      {2.3, 2.2, 1.0, 0.8, 1.2, Tex::Plaster},     // 북동: 집 A
      {4.3, 4.1, 0.7, 0.7, 5.0, Tex::Windows},     //       빌딩 5 m
      {-2.6, 2.6, 0.9, 0.9, 3.5, Tex::Windows},    // 북서: 빌딩 3.5 m
      {-4.2, 4.4, 1.0, 0.7, 1.0, Tex::Plaster},    //       집 B
      {-2.6, -2.4, 1.1, 0.8, 1.2, Tex::Plaster},   // 남서: 집 C
      {-4.3, -4.5, 0.9, 0.7, 1.0, Tex::Plaster},   //       집 D
      {2.7, -2.8, 1.0, 0.8, 6.0, Tex::Windows},    // 남동: 빌딩 6 m
      {4.5, -2.2, 0.7, 0.9, 0.9, Tex::Concrete},   //       낮은 상가 (평지붕)
      {-4.6, 1.6, 0.25, 0.25, 0.3, Tex::Crate},    // 길가 상자 둘
      {1.6, -4.6, 0.3, 0.2, 0.25, Tex::Crate},
      {0.0, 0.0, 0.16, 0.16, 2.60, Tex::Crate, 2.38},  // 열기구 바구니 (떠 있다)
  };
  w.balloons = {{0.0, 0.0, 3.55, 0.70}};  // 네거리 위에 떠 있는 열기구 (풍선 2.85 ~ 4.25 m)
  w.roofs = {  // 처마가 벽보다 10 cm 나온다
      {2.3, 2.2, 1.1, 0.9, 1.2, 0.6, Tex::RoofTile},
      {-4.2, 4.4, 1.1, 0.8, 1.0, 0.5, Tex::RoofTile},
      {-2.6, -2.4, 1.2, 0.9, 1.2, 0.7, Tex::RoofTile},
      {-4.3, -4.5, 1.0, 0.8, 1.0, 0.5, Tex::RoofTile},
  };
  w.cylinders = {
      {4.3, -4.5, 0.5, 1.2, Tex::Tank},        // 물탱크
      {0.95, 0.95, 0.04, 1.6, Tex::Stripes},   // 네거리 가로등 넷
      {-0.95, 0.95, 0.04, 1.6, Tex::Stripes},
      {0.95, -0.95, 0.04, 1.6, Tex::Stripes},
      {-0.95, -0.95, 0.04, 1.6, Tex::Stripes},
      {-1.4, 4.6, 0.15, 0.35, Tex::Barrel},    // 드럼통
  };
  return w;
}
// office — 큰 사무실 30 × 18 m (x -1 ~ 29, y -1 ~ 17): 가운데를 가로지르는 복도 (폭 2 m, y 7 ~ 9) 를 두고 남쪽은 열린 사무 공간 (책상 · 칸막이 · 기둥) 과 회의실 둘,
//   북쪽은 방 넷 (책상 · 책장). 문은 폭 1.2 m. 복도 양쪽 문이 열린 사무 공간 · 회의실 · 방을 이어서, 돌아다니면 같은 곳에 되돌아온다 (루프).
//   손에 든 RealSense 로 걸으며 SLAM 하는 시나리오용 (바닥 평평 · 벽 2.6 m · 책상 0.75 m 는 눈높이 1.3 m 보다 낮아 카메라에만 보인다).
inline World make_office() {
  World w;
  w.room = false, w.office = true;
  w.x0 = -2.0, w.x1 = 30.0, w.y0 = -2.0, w.y1 = 18.0, w.top = 2.6, w.ground_max = 0.01;
  w.ground_cell = 0.5, w.ground_pixel = 0.02, w.side_texel = 0.01, w.drone_altitude = 1.3, w.voxel = 0.1;
  constexpr double kT = 0.05;  // 벽 반두께
  constexpr double kH = 2.6;
  // 가로 벽 (y 고정, x0 ~ x1) · 세로 벽 (x 고정, y0 ~ y1). doors = 문 가운데 자리들 (폭 1.2 m 를 비운다)
  const auto hwall = [&w](double y, double xa, double xb, Tex tex, std::vector<double> doors = {}) {
    std::sort(doors.begin(), doors.end());
    double from = xa;
    for (const double d : doors) {
      if (d - 0.6 > from) w.boxes.push_back({(from + d - 0.6) / 2, y, (d - 0.6 - from) / 2, kT, kH, tex});
      from = d + 0.6;
    }
    if (xb > from) w.boxes.push_back({(from + xb) / 2, y, (xb - from) / 2, kT, kH, tex});
  };
  const auto vwall = [&w](double x, double ya, double yb, Tex tex, std::vector<double> doors = {}) {
    std::sort(doors.begin(), doors.end());
    double from = ya;
    for (const double d : doors) {
      if (d - 0.6 > from) w.boxes.push_back({x, (from + d - 0.6) / 2, kT, (d - 0.6 - from) / 2, kH, tex});
      from = d + 0.6;
    }
    if (yb > from) w.boxes.push_back({x, (from + yb) / 2, kT, (yb - from) / 2, kH, tex});
  };
  hwall(-1.0, -1.0, 29.0, Tex::Brick);  // 바깥 벽
  hwall(17.0, -1.0, 29.0, Tex::Windows);
  vwall(-1.0, -1.0, 17.0, Tex::Brick);
  vwall(29.0, -1.0, 17.0, Tex::Brick);
  hwall(7.0, -1.0, 29.0, Tex::Plaster, {3.0, 10.0, 17.0, 24.0});    // 복도 남쪽 벽
  hwall(9.0, -1.0, 29.0, Tex::Plaster, {3.0, 9.5, 17.0, 25.0});     // 복도 북쪽 벽
  vwall(11.0, -1.0, 7.0, Tex::Plaster, {3.0});                      // 열린 사무 공간 | 회의실 1
  vwall(19.0, -1.0, 7.0, Tex::Plaster, {3.0});                      // 회의실 1 | 회의실 2
  vwall(6.0, 9.0, 17.0, Tex::Plaster, {11.0});                      // 북쪽 방 사이
  vwall(13.0, 9.0, 17.0, Tex::Plaster, {11.0});
  vwall(21.0, 9.0, 17.0, Tex::Plaster, {11.0});
  // 열린 사무 공간 (x -1 ~ 11, y -1 ~ 7): 책상 줄 (눈높이 아래) · 칸막이 · 기둥 · 서랍장
  for (const double y : {1.8, 4.6}) {
    for (const double x : {2.5, 6.0}) {
      w.boxes.push_back({x, y, 1.0, 0.4, 0.75, Tex::Slats});
      w.boxes.push_back({x, y + 0.7, 0.025, 0.5, 1.3, Tex::Poster});  // 칸막이
    }
  }
  w.boxes.push_back({9.8, 3.0, 0.3, 0.5, 1.0, Tex::Crate});     // 서랍장
  w.boxes.push_back({0.2, 6.5, 0.2, 0.4, 1.8, Tex::Books});      // 책장
  w.cylinders.push_back({8.0, 3.2, 0.25, 2.6, Tex::Concrete});   // 기둥
  w.cylinders.push_back({4.2, 3.4, 0.25, 2.6, Tex::Concrete});
  w.cylinders.push_back({10.2, 6.2, 0.2, 0.5, Tex::Hedge});      // 화분
  // 회의실 둘: 큰 탁자 · 의자
  w.boxes.push_back({15.0, 3.0, 1.4, 0.6, 0.75, Tex::Slats});
  w.boxes.push_back({15.0, 3.0, 0.02, 0.02, 0.9, Tex::Poster});
  w.cylinders.push_back({12.0, 5.8, 0.18, 0.45, Tex::Stool});
  w.boxes.push_back({24.0, 2.4, 1.6, 0.7, 0.75, Tex::Slats});
  w.boxes.push_back({27.7, 4.5, 0.25, 1.4, 1.6, Tex::Books});    // 책장 (동쪽 벽)
  // 북쪽 방 넷: 책상 · 책장
  for (const double x : {2.5, 9.5, 17.0, 25.0}) {
    w.boxes.push_back({x, 14.6, 1.0, 0.45, 0.75, Tex::Slats});
    w.boxes.push_back({x - 1.6, 16.5, 0.6, 0.3, 1.9, Tex::Books});
  }
  w.boxes.push_back({2.0, 12.3, 0.3, 0.3, 0.45, Tex::Crate});
  w.cylinders.push_back({27.0, 10.3, 0.3, 1.1, Tex::Barrel});
  w.cylinders.push_back({15.5, 10.2, 0.2, 0.5, Tex::Hedge});
  // 복도 안: 기둥 둘 · 벤치 (복도 폭 2 m 라 한쪽에 붙인다)
  w.cylinders.push_back({14.0, 7.3, 0.18, 2.6, Tex::Concrete});
  w.boxes.push_back({21.0, 8.8, 0.8, 0.12, 0.45, Tex::Slats});
  return w;
}
inline World& current() {
  static World w = make_room();
  return w;
}
inline const World& world() { return current(); }
// 열기구를 옮긴다 (진실 화면의 Ctrl+끌기): 풍선 가운데를 (x, y, z) 로 — 없는 값은 그대로. 바구니 (boxes 의 떠 있는 상자) 도 같이 옮긴다
// shortcut: 3D 라이다 스레드가 읽는 동안 고친다 (double 하나씩이라 찢어진 값은 없지만 잠금은 없다), 옮기는 것이 늘면 world 에 잠금을 둔다
inline void move_balloon(std::optional<double> x, std::optional<double> y, std::optional<double> z) {
  World& w = current();
  if (w.balloons.empty()) return;
  Balloon& b = w.balloons.front();
  const double nx = x.value_or(b.x), ny = y.value_or(b.y), nz = std::max(z.value_or(b.z), b.r + 0.6);  // 바구니가 땅에 닿지 않게
  for (Box& box : w.boxes) {
    if (box.base <= 0) continue;
    box.x += nx - b.x, box.y += ny - b.y, box.base += nz - b.z, box.h += nz - b.z;
  }
  b.x = nx, b.y = ny, b.z = nz;
}

// "room" · "town" · "office". 모르는 이름이면 false (그대로 둔다). 다른 것을 만들기 전에 한 번 부른다
inline bool select(const std::string& name) {
  if (name != "room" && name != "town" && name != "office") return false;
  current() = name == "room" ? make_room() : name == "town" ? make_town() : make_office();
  return true;
}
// room 바닥의 큰 굴곡: 풀 언덕 (가우스) 과 경사로 (x 로 올라간다)
constexpr double kMoundX = 2.1, kMoundY = -0.9, kMoundHeight = 0.12, kMoundSigma = 0.14, kMoundRadius = 0.30;
constexpr double kRampX = 0.3, kRampY = 1.6, kRampHx = 0.30, kRampHy = 0.20, kRampHeight = 0.10;

inline double mound(double x, double y) {
  const double r2 = (x - kMoundX) * (x - kMoundX) + (y - kMoundY) * (y - kMoundY);
  return r2 < 0.5 ? std::exp(-r2 / (2 * kMoundSigma * kMoundSigma)) : 0.0;
}
inline bool on_ramp(double x, double y) { return std::abs(x - kRampX) <= kRampHx && std::abs(y - kRampY) <= kRampHy; }
inline double ground(double x, double y) {
  if (world().office) return 0.0;  // office: 평평
  if (!world().room) return 0.008 * std::sin(0.9 * x + 0.4) * std::cos(0.7 * y);  // town: 거의 평평 (완만한 물결 ±8 mm)
  double h = 0.012 * std::sin(1.7 * x + 0.3) * std::cos(1.3 * y) + 0.005 * std::sin(4.1 * x + 2.3 * y) + kMoundHeight * mound(x, y);
  if (on_ramp(x, y)) h = std::max(h, kRampHeight * (x - (kRampX - kRampHx)) / (2 * kRampHx));
  return h;
}

// 칸 (a, b) 마다 정해진 0 ~ 1 (판자 · 벽돌 하나하나의 색 차이)
inline double hash(int a, int b) {
  std::uint32_t h = static_cast<std::uint32_t>(a) * 374761393U + static_cast<std::uint32_t>(b) * 668265263U;
  h = (h ^ (h >> 13)) * 1274126177U;
  return ((h ^ (h >> 16)) & 0xffff) / 65535.0;
}
inline Color scaled(Color c, double k) { return {c[0] * k, c[1] * k, c[2] * k}; }
inline int cell(double v, double size) { return static_cast<int>(std::floor(v / size)); }
inline double within(double v, double size) { return v - std::floor(v / size) * size; }

// 열기구 풍선의 색: 세로 띠 12 개 (빨강 · 노랑 · 파랑), 가운데 흰 띠, 아래 입구는 짙게. azimuth (-π ~ π) · elevation (-π/2 ~ π/2)
inline Color balloon_color(double azimuth, double elevation) {
  if (elevation < -1.2) return {60, 40, 35};
  if (std::abs(elevation - 0.15) < 0.07) return {245, 245, 240};
  static const Color gores[3] = {{220, 50, 45}, {245, 200, 50}, {40, 90, 190}};
  const int gore = static_cast<int>(std::floor((azimuth + 3.14159265358979) / (2 * 3.14159265358979) * 12)) % 12;
  return gores[(gore + 12) % 3];
}

// town 바닥: 길 (아스팔트 · 가운데 노란 점선 · 가 흰 선 · 건널목), 길 옆 보도 (30 cm 판), 나머지 잔디
inline Color town_ground_color(double x, double y) {
  const double ax = std::abs(x), ay = std::abs(y);
  const bool east_west = ay < 0.75, north_south = ax < 0.75;
  if (east_west || north_south) {
    const Color asphalt = scaled({62, 64, 70}, 0.9 + 0.2 * hash(cell(x, 0.04), cell(y, 0.04)));
    if (east_west && north_south) return asphalt;  // 네거리
    const double across = east_west ? y : x, along = east_west ? ax : ay;
    if (along > 0.85 && along < 1.35) return cell(across + 0.75, 0.15) % 2 != 0 ? Color{235, 235, 235} : asphalt;  // 건널목
    if (std::abs(across) < 0.03) return within(along, 0.6) < 0.35 ? Color{235, 200, 40} : asphalt;
    return std::abs(across) > 0.68 ? Color{225, 225, 225} : asphalt;
  }
  if (ax < 1.2 || ay < 1.2) {
    const int i = cell(x, 0.3), j = cell(y, 0.3);
    return within(x, 0.3) < 0.012 || within(y, 0.3) < 0.012 ? Color{140, 138, 132} : scaled({160, 154, 144}, 0.85 + 0.25 * hash(i, j));
  }
  return scaled({70, 140, 65}, 0.75 + 0.45 * hash(cell(x, 0.05), cell(y, 0.05)));
}

// 사무실 바닥: 50 cm 카펫 타일 (줄무늬 두 가지 회색) + 복도는 밝은 타일
inline Color office_ground_color(double x, double y) {
  const int i = cell(x, 0.5), j = cell(y, 0.5);
  if (y > 7.0 && y < 9.0) return within(x, 0.6) < 0.012 || within(y, 0.6) < 0.012 ? Color{170, 170, 165} : scaled({215, 213, 205}, 0.93 + 0.12 * hash(cell(x, 0.6), cell(y, 0.6)));
  const double seam = within(x, 0.5) < 0.008 || within(y, 0.5) < 0.008 ? 0.8 : 1.0;
  return scaled((i + j) % 2 != 0 ? Color{86, 98, 118} : Color{104, 114, 132}, seam * (0.9 + 0.2 * hash(i, j)));
}

inline Color ground_color(double x, double y) {
  if (world().office) return office_ground_color(x, y);
  if (!world().room) return town_ground_color(x, y);
  if (on_ramp(x, y)) return cell(x + y, 0.08) % 2 != 0 ? Color{235, 200, 30} : Color{35, 35, 35};  // 경사로: 노랑 · 검정 빗금
  Color c;
  const double rx = (x - 1.0) / 0.5, ry = (y - 0.3) / 0.35, rug = std::sqrt(rx * rx + ry * ry);
  if (rug < 1.0) {  // 러그: 남색 테두리 + 빨강 · 베이지 고리
    c = rug > 0.88 ? Color{30, 40, 110} : static_cast<int>(rug * 5) % 2 != 0 ? Color{230, 200, 120} : Color{170, 30, 40};
  } else if (x < 1.5) {  // 나무 마루: 12 cm 판자, 길이 80 cm 를 줄마다 어긋나게
    const int row = cell(y, 0.12);
    const double along = x + hash(row, 7) * 0.8;
    c = within(y, 0.12) < 0.006 || within(along, 0.8) < 0.006 ? Color{70, 50, 35}
                                                              : scaled({170, 125, 80}, (0.8 + 0.35 * hash(cell(along, 0.8), row)) * (1 + 0.04 * std::sin(60 * y + 3 * x)));
  } else {  // 타일 30 cm: 흰색 · 청회색, 줄눈
    const int i = cell(x, 0.3), j = cell(y, 0.3);
    c = within(x, 0.3) < 0.01 || within(y, 0.3) < 0.01 ? Color{205, 205, 200} : scaled((i + j) % 2 != 0 ? Color{60, 90, 120} : Color{232, 232, 226}, 0.92 + 0.16 * hash(i, j));
  }
  const double grass = std::min(1.0, mound(x, y) * 3.0);  // 언덕은 풀
  const Color green = scaled({60, 140, 60}, 0.8 + 0.4 * hash(cell(x, 0.025), cell(y, 0.025)));
  return {c[0] + (green[0] - c[0]) * grass, c[1] + (green[1] - c[1]) * grass, c[2] + (green[2] - c[2]) * grass};
}

// 세운 면의 무늬: u = 면을 따라 가는 자리 (m), v = 높이 (m)
inline Color surface_color(Tex tex, double u, double v) {
  switch (tex) {
    case Tex::Brick: {  // 벽돌 20 × 6.5 cm, 줄마다 반 칸 어긋나게, 줄눈
      const int row = cell(v, 0.065);
      const double along = u + (row % 2 != 0 ? 0.1 : 0.0);
      return within(along, 0.2) < 0.008 || within(v, 0.065) < 0.008 ? Color{190, 188, 180} : scaled({150, 70, 55}, 0.8 + 0.4 * hash(cell(along, 0.2), row));
    }
    case Tex::Poster: {  // 크림색 칠벽 + 남색 걸레받이 + 포스터 (노란 틀 안에 빨강 · 흰색 바둑판)
      if (u > 1.2 && u < 1.6 && v > 0.18 && v < 0.42) {
        if (u < 1.22 || u > 1.58 || v < 0.20 || v > 0.40) return {240, 200, 40};
        return (cell(u, 0.05) + cell(v, 0.05)) % 2 != 0 ? Color{200, 40, 40} : Color{240, 240, 240};
      }
      return v < 0.10 ? Color{40, 60, 120} : Color{225, 215, 190};
    }
    case Tex::Slats:  // 나무 살 10 cm
      return within(u, 0.1) < 0.006 ? Color{45, 30, 20} : scaled({120, 85, 50}, 0.75 + 0.5 * hash(cell(u, 0.1), 3));
    case Tex::Crate:  // 나무 상자: 가로 판자 3.5 cm
      return within(v, 0.035) < 0.004 ? Color{90, 60, 30} : scaled({185, 140, 80}, 0.85 + 0.3 * hash(cell(v, 0.035), cell(u, 0.5)));
    case Tex::Books: {  // 책장: 16 cm 칸마다 선반, 3 cm 책등 (색 여섯 가지)
      if (within(v, 0.16) < 0.015) return {95, 65, 40};
      static const Color spines[6]{{180, 40, 40}, {40, 90, 160}, {50, 140, 80}, {220, 180, 50}, {120, 60, 140}, {230, 230, 220}};
      return scaled(spines[static_cast<int>(hash(cell(u, 0.03), cell(v, 0.16)) * 5.99)], 0.85 + 0.15 * hash(cell(u, 0.03), 11));
    }
    case Tex::Curb:  // 빨강 · 흰색 턱
      return cell(u, 0.1) % 2 != 0 ? Color{210, 50, 50} : Color{235, 235, 235};
    case Tex::Stripes:  // 기둥: 빨강 · 흰색 나선 줄무늬
      return cell(u + v * 0.5, 0.06) % 2 != 0 ? Color{210, 40, 40} : Color{240, 240, 240};
    case Tex::Barrel:  // 파란 드럼통, 노란 띠 둘
      return (v > 0.08 && v < 0.11) || (v > 0.24 && v < 0.27) ? Color{235, 200, 40} : Color{40, 90, 170};
    case Tex::Stool:
      return {140, 70, 170};
    case Tex::Windows: {  // 빌딩: 회색 벽에 창 (가로 50 cm · 세로 60 cm 마다 — 넷에 하나는 불이 켜졌다), 아래 30 cm 는 짙은 받침
      if (v < 0.3) return {70, 72, 78};
      const double a = within(u, 0.5), b = within(v - 0.3, 0.6);
      if (a > 0.08 && a < 0.42 && b > 0.12 && b < 0.50) {
        if (a < 0.10 || a > 0.40 || b < 0.14 || b > 0.48) return {235, 235, 235};  // 창틀
        const double lit = hash(cell(u, 0.5), cell(v - 0.3, 0.6));
        return lit > 0.75 ? Color{250, 220, 120} : scaled({70, 120, 170}, 0.7 + 0.5 * lit);
      }
      return scaled({170, 172, 176}, 0.94 + 0.1 * hash(cell(u, 0.5), cell(v, 0.6) + 31));
    }
    case Tex::Plaster: {  // 집 벽: 살구색 칠 + 갈색 받침, 80 cm 마다 흰 틀 창 하나
      if (v < 0.12) return {110, 80, 60};
      const double a = within(u, 0.8);
      if (a > 0.25 && a < 0.55 && v > 0.45 && v < 0.85)
        return a < 0.27 || a > 0.53 || v < 0.47 || v > 0.83 || std::abs(a - 0.40) < 0.01 ? Color{250, 250, 245} : Color{90, 140, 190};
      return scaled({232, 200, 160}, 0.95 + 0.08 * hash(cell(u, 0.2), cell(v, 0.2)));
    }
    case Tex::RoofTile: {  // 기와: 8 cm 줄, 줄마다 반 칸 어긋난 12 cm 기와 (v = 처마에서 비탈을 따라 올라간 길이)
      const int row = cell(v, 0.08);
      const double along = u + (row % 2 != 0 ? 0.06 : 0.0);
      return within(v, 0.08) < 0.01 || within(along, 0.12) < 0.008 ? Color{95, 35, 30} : scaled({185, 70, 50}, 0.8 + 0.4 * hash(cell(along, 0.12), row));
    }
    case Tex::Concrete:  // 콘크리트: 60 cm 판 이음
      return within(u, 0.6) < 0.01 || within(v, 0.6) < 0.01 ? Color{120, 120, 122} : scaled({186, 184, 178}, 0.93 + 0.12 * hash(cell(u, 0.6), cell(v, 0.6)));
    case Tex::Hedge:
      return scaled({45, 110, 50}, 0.7 + 0.6 * hash(cell(u, 0.04), cell(v, 0.04)));
    case Tex::Tank:  // 물탱크: 청록, 흰 띠
      return v > 0.50 && v < 0.58 ? Color{240, 240, 240} : scaled({40, 150, 150}, 0.9 + 0.2 * hash(cell(u, 0.3), 5));
  }
  return {180, 180, 180};
}

// 광선 (o 에서 d 로, 길이 t · |d|) 이 range 안에서 처음 닿는 곳. 색에는 빛 (위 · 옆에서 비스듬히) 이 들어 있다
struct Hit {
  bool hit = false;
  double t = 0.0;
  Color color{};
};
inline Hit cast(const double o[3], const double d[3], double range) {
  static const double light[3] = {0.40, 0.30, 0.866};
  double best = range, normal[3] = {0, 0, 1};
  Color color{};
  bool hit = false;
  for (const auto& box : world().boxes) {
    const double lo[3] = {box.x - box.hx, box.y - box.hy, box.base}, hi[3] = {box.x + box.hx, box.y + box.hy, box.h};
    double enter = 1e-6, leave = best;
    int face = -1;
    for (int axis = 0; axis < 3 && enter <= leave; ++axis) {
      if (std::abs(d[axis]) < 1e-12) {
        if (o[axis] < lo[axis] || o[axis] > hi[axis]) leave = -1.0;
        continue;
      }
      const double a = (lo[axis] - o[axis]) / d[axis], z = (hi[axis] - o[axis]) / d[axis];
      if (std::min(a, z) > enter) enter = std::min(a, z), face = axis;
      leave = std::min(leave, std::max(a, z));
    }
    if (face < 0 || enter > leave) continue;
    best = enter, hit = true;
    const double px = o[0] + best * d[0], py = o[1] + best * d[1], pz = o[2] + best * d[2];
    normal[0] = normal[1] = normal[2] = 0.0, normal[face] = d[face] > 0 ? -1.0 : 1.0;
    color = face == 2 ? scaled(surface_color(box.tex, px, 0.02), 0.9) : surface_color(box.tex, face == 0 ? py : px, pz);
  }
  for (const auto& roof : world().roofs) {  // 볼록한 다섯 면 (비탈 둘 · 박공 둘 · 밑) 으로 광선을 자른다
    const double length = std::sqrt(roof.hy * roof.hy + roof.rise * roof.rise), ridge = roof.hy * (roof.base + roof.rise);
    const double planes[5][4] = {{0, roof.rise / length, roof.hy / length, (roof.rise * roof.y + ridge) / length},    // +y 비탈 (n · p <= c 가 안쪽)
                                 {0, -roof.rise / length, roof.hy / length, (-roof.rise * roof.y + ridge) / length},  // -y 비탈
                                 {1, 0, 0, roof.x + roof.hx},
                                 {-1, 0, 0, -(roof.x - roof.hx)},
                                 {0, 0, -1, -roof.base}};
    double enter = 1e-6, leave = best;
    int face = -1;
    for (int k = 0; k < 5 && enter <= leave; ++k) {
      const double toward = planes[k][0] * d[0] + planes[k][1] * d[1] + planes[k][2] * d[2];
      const double room = planes[k][3] - (planes[k][0] * o[0] + planes[k][1] * o[1] + planes[k][2] * o[2]);
      if (std::abs(toward) < 1e-12) {
        if (room < 0) leave = -1.0;
        continue;
      }
      const double t = room / toward;
      if (toward < 0) {
        if (t > enter) enter = t, face = k;
      } else {
        leave = std::min(leave, t);
      }
    }
    if (face < 0 || enter > leave) continue;
    best = enter, hit = true;
    const double px = o[0] + best * d[0], py = o[1] + best * d[1], pz = o[2] + best * d[2];
    normal[0] = planes[face][0], normal[1] = planes[face][1], normal[2] = planes[face][2];
    color = face < 2 ? surface_color(roof.tex, px, (roof.hy - std::abs(py - roof.y)) * length / roof.hy) : face < 4 ? surface_color(Tex::Plaster, py, pz) : Color{120, 100, 85};
  }
  for (const auto& b : world().balloons) {  // 풍선 (공)
    const double ox = o[0] - b.x, oy = o[1] - b.y, oz = o[2] - b.z;
    const double qa = d[0] * d[0] + d[1] * d[1] + d[2] * d[2], qb = ox * d[0] + oy * d[1] + oz * d[2], qc = ox * ox + oy * oy + oz * oz - b.r * b.r;
    const double disc = qb * qb - qa * qc;
    if (disc < 0) continue;
    const double t = (-qb - std::sqrt(disc)) / qa;
    if (t <= 1e-6 || t >= best) continue;
    best = t, hit = true;
    normal[0] = (ox + t * d[0]) / b.r, normal[1] = (oy + t * d[1]) / b.r, normal[2] = (oz + t * d[2]) / b.r;
    color = balloon_color(std::atan2(normal[1], normal[0]), std::asin(std::clamp(normal[2], -1.0, 1.0)));
  }
  for (const auto& cyl : world().cylinders) {
    const double ox = o[0] - cyl.x, oy = o[1] - cyl.y;
    const double qa = d[0] * d[0] + d[1] * d[1], qb = ox * d[0] + oy * d[1], qc = ox * ox + oy * oy - cyl.r * cyl.r;
    const double disc = qb * qb - qa * qc;
    if (qa > 1e-12 && disc > 0) {  // 옆면
      const double t = (-qb - std::sqrt(disc)) / qa, pz = o[2] + t * d[2];
      if (t > 1e-6 && t < best && pz >= 0 && pz <= cyl.h) {
        best = t, hit = true;
        normal[0] = (ox + t * d[0]) / cyl.r, normal[1] = (oy + t * d[1]) / cyl.r, normal[2] = 0.0;
        color = surface_color(cyl.tex, std::atan2(normal[1], normal[0]) * cyl.r, pz);
      }
    }
    if (d[2] < -1e-9) {  // 윗면
      const double t = (cyl.h - o[2]) / d[2], px = ox + t * d[0], py = oy + t * d[1];
      if (t > 1e-6 && t < best && px * px + py * py <= cyl.r * cyl.r) {
        best = t, hit = true, normal[0] = normal[1] = 0.0, normal[2] = 1.0;
        color = scaled(surface_color(cyl.tex, 0.0, 0.0), px * px + py * py > cyl.r * cyl.r * 0.6 ? 0.8 : 1.1);
      }
    }
  }
  // 바닥 (굴곡): 광선을 따라 걷는다 — 걸음은 바닥과의 틈에 비례 (바닥 기울기가 완만해 지나치지 않는다), 넘어가면 그 사이를 반씩 좁힌다
  for (double t = 0.02, before = 0.0; t < best;) {
    const double z = o[2] + t * d[2];
    if (d[2] >= 0 && z > world().ground_max) break;
    const double gap = z - ground(o[0] + t * d[0], o[1] + t * d[1]);
    if (gap <= 0) {
      double a = before, e = t;
      for (int i = 0; i < 8; ++i) {
        const double m = (a + e) / 2;
        (o[2] + m * d[2] > ground(o[0] + m * d[0], o[1] + m * d[1]) ? a : e) = m;
      }
      best = e, hit = true;
      const double px = o[0] + best * d[0], py = o[1] + best * d[1], g = ground(px, py);
      const double nx = -(ground(px + 0.005, py) - g) / 0.005, ny = -(ground(px, py + 0.005) - g) / 0.005, n = std::sqrt(nx * nx + ny * ny + 1.0);
      normal[0] = nx / n, normal[1] = ny / n, normal[2] = 1.0 / n;
      color = ground_color(px, py);
      break;
    }
    before = t, t += std::max(0.004, gap * 0.6);
  }
  if (!hit) return {};
  return {true, best, scaled(color, 0.5 + 0.5 * std::max(0.0, normal[0] * light[0] + normal[1] * light[1] + normal[2] * light[2]))};
}
}  // namespace scene
