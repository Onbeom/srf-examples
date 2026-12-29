#pragma once
// 그림 속의 로봇 하나: 어느 자세에서 링크가 어디 있고 어떻게 보이나 (URDF 의 visual)
#include <map>
#include <string>
#include <vector>

#include "srf_engine/urdf.hpp"
#include "srf_simulator/render/scene_renderer.hpp"

namespace openarm_recycling {

class RobotFigure {
 public:
  using Joints = std::map<std::string, double>;
  using Poses = std::map<std::string, srf_simulator::render::Pose>;

  RobotFigure(const std::string& urdf, const std::map<std::string, std::string>& packages);  // urdf: 파일

  [[nodiscard]] const srf_engine::UrdfRobot& urdf() const { return urdf_; }
  [[nodiscard]] Poses links(const srf_simulator::render::Pose& base, const Joints& joints) const;
  void add_instances(const srf_simulator::render::Pose& base, const Joints& joints, std::vector<srf_simulator::render::Instance>& out) const;

 private:
  srf_engine::UrdfRobot urdf_;
  srf_simulator::render::RobotMesh mesh_;
};

}  // namespace openarm_recycling
