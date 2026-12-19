#pragma once

// 고른 월드 (world/scene.hpp 의 식 — scene::select) 를 렌더 인스턴스로 만든다 — 진실 화면과 카메라가 이 같은 장면을 그린다 (recycling-ws 의 RecyclingWorld::add_render_instances 자리).
//   바닥: 굴곡을 그대로 담은 격자 메시 + 구운 무늬 (마루 · 타일 · 러그 · 풀 언덕 · 경사로 빗금)        상자 · 원기둥: 면마다 무늬 (벽돌 · 포스터 · 책장 …)
#include <vector>

#include "srf_simulator/render/scene_renderer.hpp"

namespace multi_control::sim {

namespace render = srf_simulator::render;

// 움직이지 않는 것 전부. 한 번 만들어 두고 복사해 쓴다 (메시 · 텍스처는 공유된다)
[[nodiscard]] std::vector<render::Instance> build_world_instances();

// 열기구 (town): 진실 화면에서 Ctrl+끌기로 옮긴다 (view/scene_edit → main 의 shared_scene.edit → scene::move_balloon).
// 풍선 · 바구니는 풍선 가운데 기준으로 만들고, place_balloon 이 지금 자리 (scene::world().balloons) 로 놓는다
constexpr int kBalloonId = 9000;  // 풍선 렌더 인스턴스의 물체 번호 (view/scene_pick 이 집는다)
[[nodiscard]] std::vector<render::Instance> build_balloon_instances();
void place_balloon(std::vector<render::Instance>& parts);

}  // namespace multi_control::sim
