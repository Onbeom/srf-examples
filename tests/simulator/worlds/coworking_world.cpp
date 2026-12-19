#include "worlds/coworking_world.hpp"

#include <cmath>
#include <memory>

#include "srf_simulator/objects/acoustic_ceiling/acoustic_ceiling.hpp"
#include "srf_simulator/objects/arc_desk/arc_desk.hpp"
#include "srf_simulator/objects/ceiling_diffuser/ceiling_diffuser.hpp"
#include "srf_simulator/objects/ceiling_grid/ceiling_grid.hpp"
#include "srf_simulator/objects/ceiling_speaker/ceiling_speaker.hpp"
#include "srf_simulator/objects/exit_sign/exit_sign.hpp"
#include "srf_simulator/objects/pendant_light/pendant_light.hpp"
#include "srf_simulator/objects/smoke_detector/smoke_detector.hpp"
#include "srf_simulator/objects/sprinkler/sprinkler.hpp"
#include "srf_simulator/objects/ceiling_light/ceiling_light.hpp"
#include "srf_simulator/objects/desk/desk.hpp"
#include "srf_simulator/objects/desk_lamp/desk_lamp.hpp"
#include "srf_simulator/objects/gabion/gabion.hpp"
#include "srf_simulator/objects/door/door.hpp"
#include "srf_simulator/objects/floor_damage/floor_damage.hpp"
#include "srf_simulator/objects/floor_outlet/floor_outlet.hpp"
#include "srf_simulator/objects/glass_partition/glass_partition.hpp"
#include "srf_simulator/objects/laptop/laptop.hpp"
#include "srf_simulator/objects/litter/litter.hpp"
#include "srf_simulator/objects/monitor/monitor.hpp"
#include "srf_simulator/objects/mural_wall/mural_wall.hpp"
#include "srf_simulator/objects/office_chair/office_chair.hpp"
#include "srf_simulator/objects/olive_tree/olive_tree.hpp"
#include "srf_simulator/objects/parquet_floor/parquet_floor.hpp"
#include "srf_simulator/objects/pedestal/pedestal.hpp"
#include "srf_simulator/objects/potted_plant/potted_plant.hpp"
#include "srf_simulator/objects/reception_counter/reception_counter.hpp"
#include "srf_simulator/objects/step_platform/step_platform.hpp"
#include "srf_simulator/objects/wall_segment/wall_segment.hpp"
#include "srf_simulator/objects/solid/variation.hpp"
#include "srf_simulator/objects/white_column/white_column.hpp"
#include "srf_simulator/objects/window_wall/window_wall.hpp"

namespace scenario {

using namespace srf_simulator;  // 기본 제공 사무실 물건 (Desk · OfficeChair …) · texture_path

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kWidth = 22.0, kDepth = 14.0, kCeiling = 2.9;
}  // namespace

CoworkingWorld::CoworkingWorld(unsigned seed) {
  enable_physics();
  // seed: 물건마다 다른 seed (모양 · 색 · 소품) 와, 의자를 사람이 막 쓰고 간 듯 조금씩 돌려 놓는 각도
  Variation v(seed);
  unsigned next = seed * 1000U;
  const auto jitter = [&](double yaw, double amount) { return yaw + v.uniform(-amount, amount); };
  // mess: 흐트러짐 정도 (0 = 자로 잰 듯 그대로 — 벽 · 기둥 · 천장 / 1 ≈ ±6 cm · ±3° / 3 ≈ ±18 cm · ±9° — 사람이 쓰다 둔 물건)
  const auto put = [&](auto object, double x, double y, double yaw = 0.0, double mess = 0.0) {
    add(std::move(object), srf_engine::msgs::Pose2D{x + v.uniform(-0.06, 0.06) * mess, y + v.uniform(-0.06, 0.06) * mess, yaw + v.uniform(-0.05, 0.05) * mess});
  };

  // 바닥 · 천장 · 천장 설비
  put(std::make_unique<ParquetFloor>(kWidth, kDepth, next++), kWidth / 2, kDepth / 2);
  put(std::make_unique<AcousticCeiling>(kWidth, kDepth, kCeiling), kWidth / 2, kDepth / 2);
  for (const double x : {3.0, 7.0, 11.0, 15.0, 19.0}) {
    for (const double y : {3.0, 7.0, 11.0}) put(std::make_unique<CeilingLight>(kCeiling), x, y);
  }
  for (const double x : {5.0, 9.0, 13.0, 17.0}) {
    for (const double y : {5.0, 9.0}) put(std::make_unique<CeilingDiffuser>(kCeiling), x, y);
  }

  // 천장 설비: 판 이음줄 · 연기 감지기 · 스프링클러 (격자를 따라, 조금씩 어긋나게) · 스피커 · 비상구 유도등 · 책상 줄 위 펜던트 조명
  put(std::make_unique<CeilingGrid>(kWidth, kDepth, kCeiling), kWidth / 2, kDepth / 2);
  for (double x = 2.0; x < kWidth - 1.0; x += 3.6) {
    for (double y = 2.4; y < kDepth - 1.0; y += 3.6) put(std::make_unique<Sprinkler>(kCeiling, next++), x + v.uniform(-0.15, 0.15), y + v.uniform(-0.15, 0.15));
  }
  for (const double x : {4.0, 10.5, 17.0}) put(std::make_unique<SmokeDetector>(kCeiling, next++), x + v.uniform(-0.4, 0.4), 6.6 + v.uniform(-0.4, 0.4));
  for (const double x : {2.5, 8.5, 14.5, 20.0}) put(std::make_unique<CeilingSpeaker>(kCeiling, next++), x + v.uniform(-0.3, 0.3), 11.0 + v.uniform(-0.3, 0.3));
  put(std::make_unique<ExitSign>(kCeiling, next++), 1.2, 6.0, kPi / 2);
  put(std::make_unique<ExitSign>(kCeiling, next++), 20.5, 12.8, 0.0);
  for (const double x : {3.5, 7.5, 14.5, 18.5}) put(std::make_unique<PendantLight>(1.6, kCeiling, 0.85, next++), x, 7.2);

  // 벽: 남 · 북은 흰 벽 (북쪽에 주황 포인트 벽), 서쪽은 벽화 벽과 유리 칸막이, 동쪽은 통창
  // 남쪽 벽: 문 (x 4.0, 폭 0.95) 자리를 비우고 두 조각
  constexpr double kDoorX = 4.0, kDoorW = 0.95;
  put(std::make_unique<WallSegment>(kDoorX - kDoorW / 2.0 - 0.06 + 0.05, 0.12, kCeiling, std::array<double, 3>{0.93, 0.93, 0.91}, next++), (kDoorX - kDoorW / 2.0 - 0.06 - 0.05) / 2.0, 0.0);
  put(std::make_unique<WallSegment>(kWidth + 0.05 - (kDoorX + kDoorW / 2.0 + 0.06), 0.12, kCeiling, std::array<double, 3>{0.93, 0.93, 0.91}, next++),
      (kDoorX + kDoorW / 2.0 + 0.06 + kWidth + 0.05) / 2.0, 0.0);
  put(std::make_unique<WallSegment>(kDoorW + 0.12, 0.12, kCeiling - 2.15, std::array<double, 3>{0.93, 0.93, 0.91}, next++), kDoorX, 0.0);  // 문 위 벽 (아래 2.15 m 는 비운다)
  put(std::make_unique<Door>(kDoorW, 2.1, 0.12, next++), kDoorX, 0.0);
  put(std::make_unique<WallSegment>(16.0, 0.12, kCeiling, std::array<double, 3>{0.93, 0.93, 0.91}, next++), 14.0, kDepth);
  put(std::make_unique<WallSegment>(6.1, 0.12, kCeiling, std::array<double, 3>{0.93, 0.45, 0.14}, next++), 3.0, kDepth);
  put(std::make_unique<MuralWall>(8.0, kCeiling), 0.0, 10.0, kPi / 2);
  put(std::make_unique<GlassPartition>(6.0, kCeiling), 0.0, 3.0, kPi / 2);
  put(std::make_unique<WindowWall>(kDepth, kCeiling), kWidth, kDepth / 2, -kPi / 2);

  // 흰 기둥
  for (const double x : {6.0, 11.0, 16.0}) {
    for (const double y : {5.5, 9.0}) put(std::make_unique<WhiteColumn>(kCeiling, next++), x, y);
  }

  // 앞쪽 곡선 벤치 책상: 호의 원점 (11, -0.5), 반지름 5 — 의자는 호 안쪽에서 바깥 (책상) 을 본다
  constexpr double kCx = 11.0, kCy = -0.5, kR = 5.0;
  put(std::make_unique<ArcDesk>(kR, 25.0, 155.0, 0.8, next++), kCx, kCy, 0.0, 0.5);
  for (int i = 0; i < 7; ++i) {
    const double t = (40.0 + 15.0 * i) * kPi / 180.0;
    put(std::make_unique<OfficeChair>(0.45, next++), kCx + (kR - 0.8) * std::cos(t) + v.uniform(-0.1, 0.1), kCy + (kR - 0.8) * std::sin(t) + v.uniform(-0.1, 0.1),
        jitter(t, 0.5));
    // 서랍장: 책상 아래 다리 판 (9 개, 같은 간격) 사이 가운데 · 책상 폭 안 (의자 쪽으로 튀어나오면 의자와 겹친다)
    const double a0 = 25.0 * kPi / 180.0 + 0.04, gap = (130.0 * kPi / 180.0 - 0.08) / 8.0, tp = a0 + gap * (i + 0.5);
    put(std::make_unique<Pedestal>(next++), kCx + (kR - 0.05) * std::cos(tp), kCy + (kR - 0.05) * std::sin(tp), tp + kPi, 0.5);
    if (i % 2 == 0) {
      put(std::make_unique<Monitor>(Desk::kTopHeight, next++), kCx + (kR - 0.15) * std::cos(t), kCy + (kR - 0.15) * std::sin(t), t + kPi, 1.0);
      put(std::make_unique<DeskLamp>(Desk::kTopHeight, next++), kCx + (kR + 0.2) * std::cos(t + 0.12), kCy + (kR + 0.2) * std::sin(t + 0.12), t + kPi, 1.0);  // 팔이 앉은 사람 쪽 (모니터와 같은 방향) 으로
    } else {
      put(std::make_unique<Laptop>(Desk::kTopHeight, next++), kCx + (kR - 0.3) * std::cos(t), kCy + (kR - 0.3) * std::sin(t), t + kPi, 1.0);
    }
  }

  // 뒤쪽 직선 책상 줄 (흰 상판): 의자는 책상을 마주 본다
  for (const double x : {3.5, 7.5, 14.5, 18.5}) {
    put(std::make_unique<Desk>(2.0, 0.8, std::array<double, 3>{0.95, 0.95, 0.94}, next++), x, 7.2, 0.0, 1.0);
    put(std::make_unique<OfficeChair>(0.45, next++), x - 0.4 + v.uniform(-0.08, 0.08), 6.3 + v.uniform(-0.1, 0.05), jitter(kPi / 2, 0.45));
    put(std::make_unique<OfficeChair>(0.45, next++), x + 0.4 + v.uniform(-0.08, 0.08), 6.3 + v.uniform(-0.1, 0.05), jitter(kPi / 2, 0.45));
    put(std::make_unique<Pedestal>(next++), x + 0.55, 7.2, -kPi / 2, 0.8);  // 책상 오른쪽 아래: 다리 판 (x ±0.92) 안쪽 — 겹쳐 놓으면 물리가 둘을 튕겨 낸다
    put(std::make_unique<Monitor>(Desk::kTopHeight, next++), x - 0.5, 7.35, -kPi / 2, 1.0);
    put(std::make_unique<Monitor>(Desk::kTopHeight, next++), x + 0.5, 7.35, -kPi / 2, 1.0);
    put(std::make_unique<DeskLamp>(Desk::kTopHeight, next++), x, 7.5, -kPi / 2, 1.0);  // 모니터 (-π/2) 와 같은 쪽으로 뻗는다
  }

  // 단상과 접수대, 돌망태 화단, 식물
  put(std::make_unique<StepPlatform>(8.0, 3.0, 0.3, next++), 11.0, 12.3);
  put(std::make_unique<ReceptionCounter>(3.0, 0.6, next++), 19.0, 11.5, 0.0, 0.7);
  put(std::make_unique<Gabion>(1.8, 0.5, 0.9, next++), 19.8, 3.8, 0.0, 0.3);
  put(std::make_unique<OliveTree>(next++), 19.8, 4.7, v.uniform(0.0, 6.28), 1.5);
  put(std::make_unique<PottedPlant>(1.2, next++), 1.0, 1.0, v.uniform(0.0, 6.28), 2.0);
  put(std::make_unique<PottedPlant>(1.0, next++), 21.0, 13.0, v.uniform(0.0, 6.28), 2.0);
  put(std::make_unique<PottedPlant>(1.1, next++), 5.0, 12.9, v.uniform(0.0, 6.28), 2.0);
  put(std::make_unique<PottedPlant>(0.9, next++), 16.4, 7.6, v.uniform(0.0, 6.28), 2.0);
  put(std::make_unique<PottedPlant>(1.3, next++), 21.0, 8.0, v.uniform(0.0, 6.28), 2.0);

  // 바닥 콘센트와 전선: 책상마다 근처 바닥에서 책상 다리로
  for (const double x : {3.5, 7.5, 14.5, 18.5}) put(std::make_unique<FloorOutlet>(-0.85 + v.uniform(-0.05, 0.05), 0.35, 0.75, next++), x + v.uniform(0.3, 0.6), 6.65 + v.uniform(-0.1, 0.1), 0.0);
  for (int i = 0; i < 4; ++i) {
    const double t = (45.0 + 30.0 * i) * kPi / 180.0;
    put(std::make_unique<FloorOutlet>(0.55 * std::cos(t), 0.55 * std::sin(t), 0.75, next++), kCx + (kR - 0.6) * std::cos(t + 0.06), kCy + (kR - 0.6) * std::sin(t + 0.06));
  }

  // 낡음: 마루가 들뜨고 깨진 자리 몇 곳 · 바닥 여기저기 쓰레기 (월드 seed 로 자리 · 개수가 다르다)
  for (int i = 0, n = 2 + v.pick(3); i < n; ++i) put(std::make_unique<FloorDamage>(v.uniform(0.5, 1.1), next++), v.uniform(1.0, kWidth - 1.0), v.uniform(1.0, 10.0));
  for (int i = 0, n = 6 + v.pick(6); i < n; ++i) put(std::make_unique<Litter>(v.uniform(0.3, 1.0), next++), v.uniform(0.8, kWidth - 0.8), v.uniform(0.8, kDepth - 1.5));
}

}  // namespace scenario
