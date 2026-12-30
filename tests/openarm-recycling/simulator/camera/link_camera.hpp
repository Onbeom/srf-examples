#pragma once
// 로봇의 링크에 단 카메라 하나: 렌즈 값과 다는 자리 (configs/line.yaml 의 cameras)
#include <string>

#include "srf_engine/util/json.hpp"
#include "srf_simulator/render/scene_renderer.hpp"

namespace openarm_recycling {

class LinkCamera {
 public:
  explicit LinkCamera(const srf_engine::Json& values);

  [[nodiscard]] const std::string& link() const { return link_; }
  // link: 그 링크의 자리. more_tilt_deg: 적힌 숙임에 더한다. off · turn: 단 자리의 오차 (m, rad — 링크의 축으로)
  [[nodiscard]] srf_simulator::render::Camera at(const srf_simulator::render::Pose& link, double more_tilt_deg = 0.0, const srf_simulator::render::Vec3& off = {}, const srf_simulator::render::Vec3& turn = {}) const;

 private:
  std::string link_;
  double color_y_, tilt_deg_;
  srf_simulator::render::Camera lens_;
};

}  // namespace openarm_recycling
