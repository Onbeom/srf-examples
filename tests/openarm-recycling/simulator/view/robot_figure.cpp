#include "view/robot_figure.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace openarm_recycling {

namespace {
srf_engine::UrdfRobot read(const std::string& path) {
  std::ifstream file(path);
  std::stringstream text;
  if (!(text << file.rdbuf())) throw std::runtime_error("cannot read " + path);
  return srf_engine::parse_urdf(text.str());
}
}  // namespace

RobotFigure::RobotFigure(const std::string& urdf, const std::map<std::string, std::string>& packages) : urdf_(read(urdf)), mesh_(urdf, packages) {}

RobotFigure::Poses RobotFigure::links(const srf_simulator::render::Pose& base, const Joints& joints) const { return srf_simulator::render::forward_kinematics(urdf_, base, joints); }

void RobotFigure::add_instances(const srf_simulator::render::Pose& base, const Joints& joints, std::vector<srf_simulator::render::Instance>& out) const {
  const std::size_t from = out.size();
  mesh_.add_instances(srf_engine::msgs::Pose2D{}, joints, out);  // 바닥에 선 자세만 받는다: 받침대 위로는 여기서 옮긴다
  for (std::size_t i = from; i < out.size(); ++i) out[i].pose = base * out[i].pose;
}

}  // namespace openarm_recycling
