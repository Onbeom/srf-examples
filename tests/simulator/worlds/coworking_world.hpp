#pragma once
// 코워킹 사무실 22 × 14 m, 천장 2.9 m — 실제 사무실 사진 (Vecteezy "busy coworking office space") 을 보고 재구성한 열린 사무 공간.
//   원목 마루 · 흰 타공 천장 (환기구 · 조명판) · 흰 기둥 · 곡선 벤치 책상과 직선 책상 줄 · 주황/검정 메시 의자 · 이동 수납장 ·
//   모니터 · 스탠드 · 노트북 · 오른쪽 통창과 주황 블라인드 · 왼쪽 벽화 벽과 유리 칸막이 · 뒤쪽 단상과 접수대 · 돌망태 화단 · 식물.
//   모든 것은 objects/ 의 오브젝트다. 사진 파일은 저장소에 없다 (약관상 재배포 금지) — 배치와 재질만 눈으로 보고 옮겼다.
#include "srf_simulator/world.hpp"

namespace scenario {

class CoworkingWorld final : public srf_simulator::World {
 public:
  explicit CoworkingWorld(unsigned seed = 1);  // seed: 물건마다 모양 · 색 · 소품 · 의자 각도가 달라진다 (같은 seed = 같은 사무실)
};

}  // namespace scenario
