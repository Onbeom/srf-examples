#include "worlds/office_world.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#include "srf_simulator/objects/barrel/barrel.hpp"
#include "srf_simulator/objects/bench/bench.hpp"
#include "srf_simulator/objects/bookshelf/bookshelf.hpp"
#include "srf_simulator/objects/cabinet/cabinet.hpp"
#include "srf_simulator/objects/chair/chair.hpp"
#include "srf_simulator/objects/crate/crate.hpp"
#include "srf_simulator/objects/desk/desk.hpp"
#include "srf_simulator/objects/partition/partition.hpp"
#include "srf_simulator/objects/pillar/pillar.hpp"
#include "srf_simulator/objects/planter/planter.hpp"
#include "srf_simulator/objects/table/table.hpp"
#include "srf_simulator/objects/wall_segment/wall_segment.hpp"

namespace scenario {

using namespace srf_simulator;  // 기본 제공 사무실 물건 (Desk · OfficeChair …) · texture_path

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kThick = 0.1, kDoor = 1.2;
}  // namespace

OfficeWorld::OfficeWorld() {
  enable_physics();
  const auto put = [&](auto object, double x, double y, double yaw = 0.0) { add(std::move(object), srf_engine::msgs::Pose2D{x, y, yaw}); };
  // 벽: 문 가운데 자리들 (폭 kDoor) 을 비우고 나머지를 조각으로 놓는다. 가로 = yaw 0, 세로 = yaw 90°
  const auto wall = [&](bool horizontal, double fixed, double from, double to, std::vector<double> doors) {
    std::sort(doors.begin(), doors.end());
    const auto piece = [&](double a, double b) {
      if (b - a <= 1e-6) return;
      const double mid = (a + b) / 2.0;
      put(std::make_unique<WallSegment>(b - a + kThick, kThick), horizontal ? mid : fixed, horizontal ? fixed : mid, horizontal ? 0.0 : kPi / 2.0);
    };
    double at = from;
    for (const double d : doors) {
      piece(at, d - kDoor / 2);
      at = d + kDoor / 2;
    }
    piece(at, to);
  };
  const auto hwall = [&](double y, double xa, double xb, std::vector<double> doors = {}) { wall(true, y, xa, xb, std::move(doors)); };
  const auto vwall = [&](double x, double ya, double yb, std::vector<double> doors = {}) { wall(false, x, ya, yb, std::move(doors)); };

  hwall(-1.0, -1.0, 29.0);  // 바깥 벽
  hwall(17.0, -1.0, 29.0);
  vwall(-1.0, -1.0, 17.0);
  vwall(29.0, -1.0, 17.0);
  hwall(7.0, -1.0, 29.0, {3.0, 10.0, 17.0, 24.0});  // 복도 남쪽 벽
  hwall(9.0, -1.0, 29.0, {3.0, 9.5, 17.0, 25.0});   // 복도 북쪽 벽
  vwall(11.0, -1.0, 7.0, {3.0});                    // 열린 사무 공간 | 회의실 1
  vwall(19.0, -1.0, 7.0, {3.0});                    // 회의실 1 | 회의실 2
  vwall(6.0, 9.0, 17.0, {11.0});                    // 북쪽 방 사이
  vwall(13.0, 9.0, 17.0, {11.0});
  vwall(21.0, 9.0, 17.0, {11.0});

  // 열린 사무 공간: 책상 줄 · 칸막이 · 서랍장 · 책장 · 기둥 · 화분 · 의자 · 상자
  for (const double y : {1.8, 4.6}) {
    for (const double x : {2.5, 6.0}) {
      put(std::make_unique<Desk>(2.0, 0.8), x, y);
      put(std::make_unique<Partition>(1.0), x, y + 0.7, kPi / 2.0);
      put(std::make_unique<Chair>(), x, y - 0.8);
    }
  }
  put(std::make_unique<Cabinet>(0.6, 1.0, 1.0), 9.8, 3.0);
  put(std::make_unique<Bookshelf>(0.4, 0.8, 1.8), 0.2, 6.5);
  put(std::make_unique<Pillar>(), 8.0, 3.2);
  put(std::make_unique<Pillar>(), 4.2, 3.4);
  put(std::make_unique<Planter>(), 10.2, 6.2);
  put(std::make_unique<Crate>(), 5.0, 6.2);
  // 회의실 둘: 큰 탁자 · 의자 · 책장
  put(std::make_unique<Table>(2.8, 1.2), 15.0, 3.0);
  put(std::make_unique<Chair>(), 12.0, 5.8);
  put(std::make_unique<Table>(3.2, 1.4), 24.0, 2.4);
  put(std::make_unique<Bookshelf>(0.5, 2.8, 1.6), 27.7, 4.5);
  // 북쪽 방 넷: 책상 · 책장
  for (const double x : {2.5, 9.5, 17.0, 25.0}) {
    put(std::make_unique<Desk>(2.0, 0.9), x, 14.6);
    put(std::make_unique<Bookshelf>(1.2, 0.6, 1.9), x - 1.6, 16.5);
  }
  put(std::make_unique<Crate>(0.6, 0.45), 2.0, 12.3);
  put(std::make_unique<Barrel>(), 27.0, 10.3);
  put(std::make_unique<Planter>(), 15.5, 10.2);
  // 복도 안: 기둥 · 벤치
  put(std::make_unique<Pillar>(0.18, 2.6), 14.0, 7.3);
  put(std::make_unique<Bench>(1.6, 0.24), 21.0, 8.8);
}

}  // namespace scenario
