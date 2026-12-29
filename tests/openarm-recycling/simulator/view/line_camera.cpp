#include "view/line_camera.hpp"

#include <QImage>

#include <stdexcept>
#include <utility>

#include "srf_simulator/render/gpu_renderer.hpp"
#include "srf_simulator/render/scene_source.hpp"

namespace openarm_recycling {

namespace render = srf_simulator::render;

namespace {
render::Vec3 point(const srf_engine::Json& three) { return {three.as_array().at(0).as_double(), three.as_array().at(1).as_double(), three.as_array().at(2).as_double()}; }
}  // namespace

LineCamera::LineCamera(BeltLine& line, const srf_engine::Json& views) : line_(line), views_(views) {
  const auto& body = line.settings().robots.front().object;
  mesh_ = std::make_unique<render::RobotMesh>(body.urdf, body.packages);
  if (const auto& light = line.settings().lighting; light.key) light_.key = static_cast<float>(*light.key);
  if (const auto& light = line.settings().lighting; light.fill) light_.fill = static_cast<float>(*light.fill);
}

std::vector<std::string> LineCamera::views() const {
  std::vector<std::string> out;
  for (const auto& [name, view] : views_.as_object()) out.push_back(name);
  return out;
}

void LineCamera::take(const std::string& view, const std::string& file, std::vector<render::Instance> more) const {
  const auto& v = views_[view];
  render::Camera camera;
  camera.width = 1600, camera.height = 900;
  camera.set_fov(v["fov"].as_double() * 3.14159265358979 / 180.0);
  camera.world_from_optical = render::Pose::scale_free_look(point(v["from"]), point(v["to"]));
  auto instances = std::move(more);
  render::add_basic_world_instances(line_.world(), instances);
  for (const auto& robot : line_.robots()) mesh_->add_instances(robot->body(), robot->body().joint_positions(), instances);
  render::Frame frame;
  render::render_camera(camera, instances, light_, frame);
  const QImage image(frame.rgb.data(), frame.width, frame.height, frame.width * 3, QImage::Format_RGB888);
  if (!image.save(QString::fromStdString(file))) throw std::runtime_error("cannot write " + file);
}

}  // namespace openarm_recycling
