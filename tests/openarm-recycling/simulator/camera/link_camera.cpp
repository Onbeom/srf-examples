#include "camera/link_camera.hpp"

namespace openarm_recycling {

namespace {
constexpr double kDegree = 3.14159265358979 / 180.0;
}

LinkCamera::LinkCamera(const srf_engine::Json& values) : link_(values["link"].as_string()), color_y_(values["color_y"].as_double()), tilt_deg_(values["tilt_deg"].as_double()) {
  lens_.width = static_cast<int>(values["width"].as_int()), lens_.height = static_cast<int>(values["height"].as_int());
  lens_.fx = values["fx"].as_double(), lens_.fy = values["fy"].as_double(), lens_.cx = values["cx"].as_double(), lens_.cy = values["cy"].as_double();
  lens_.near = 0.02;
}

srf_simulator::render::Camera LinkCamera::at(const srf_simulator::render::Pose& link, double more_tilt_deg, const srf_simulator::render::Vec3& off, const srf_simulator::render::Vec3& turn) const {
  using srf_simulator::render::Pose;
  auto lens = lens_;
  const Pose mounted = Pose::rpy({off.x, off.y, off.z}, {turn.x, (tilt_deg_ + more_tilt_deg) * kDegree + turn.y, turn.z});
  // 링크 (x 앞 · y 왼쪽 · z 위) → 색 센서의 자리 → 광학 좌표 (z 앞 · x 오른쪽 · y 아래)
  lens.world_from_optical = link * mounted * Pose::rpy({0.0, color_y_, 0.0}, {-90 * kDegree, 0.0, -90 * kDegree});
  return lens;
}

}  // namespace openarm_recycling
