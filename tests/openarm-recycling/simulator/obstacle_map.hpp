#pragma once
// 월드의 안 움직이는 것 (벨트 · 난간 · 받침대 · 통) 을 팔의 충돌 지도로
#include "srf_manipulation/planning_scene.hpp"
#include "srf_simulator/world.hpp"

namespace openarm_recycling {

// 부딪히는 상자만 본다: 이 월드에서 팔 가까이 있는 것은 모두 상자다. around: 로봇이 선 자리 — 둘레 1 m, 높이 0.4 – 1.6 m
[[nodiscard]] srf_manipulation::PlanningScene::Map obstacle_map(const srf_simulator::World& world, const srf_engine::msgs::Pose2D& around);

}  // namespace openarm_recycling
