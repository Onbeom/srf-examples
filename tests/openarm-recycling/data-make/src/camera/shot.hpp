#pragma once
// 한 장을 어떻게 찍나: 어느 카메라가 어디서, 어떤 빛에서, 얼마나 오래
#include <string>

#include "srf_simulator/render/scene_renderer.hpp"

namespace openarm_recycling::data_make {

struct Shot {
  std::string camera;  // chest · left_wrist · right_wrist
  srf_simulator::render::Camera lens;
  srf_simulator::render::Lighting light;
  double exposure = 0.0;  // s: 이 동안 벨트가 흐른 만큼 번진다
};

}  // namespace openarm_recycling::data_make
