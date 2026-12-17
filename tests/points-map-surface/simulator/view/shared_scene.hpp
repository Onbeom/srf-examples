#pragma once

#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include "render/scene_renderer.hpp"

namespace points_map_surface::sim {

// 시뮬레이션 스레드가 채우고(30Hz) 화면 스레드가 복사해 그린다. 메시는 불변이라 복사가 싸다.
struct SharedScene {
  std::mutex mutex;
  std::vector<render::Instance> instances;
  // 진실 화면에서 사람이 장면을 고친다 (Ctrl+드래그). JSON 한 줄을 시뮬레이션 스레드로 넘긴다. 비어 있으면 편집 불가 (스크린샷 등)
  std::function<void(const std::string&)> edit;
  double next_wall = 0.0;  // 실시간 기준 — 배속과 무관하게 화면 갱신은 60Hz로 제한
  // 3D 자리에 적는 글 (object-detector: 3D 상자의 종류) — GPU 화면만 그린다
  struct Label {
    render::Vec3 at;
    std::string text;
  };
  std::vector<Label> labels;
  double view_distance = 2.6;  // 진실 화면이 처음 로봇을 보는 거리 (m) — 넓은 월드는 멀리서. 창을 만들기 전에 정한다
  bool lidar = true;  // 로봇에 2D 라이다가 있다: 진실 화면에 라이다 점을 그린다 (L 키). 창을 만들기 전에 정한다
  bool holonomic = false;  // 로봇이 옆걸음 · 오르내림도 한다 (드론): 화면의 키가 늘어난다 (U/O · I/K). 창을 만들기 전에 정한다
};

}  // namespace points_map_surface::sim
