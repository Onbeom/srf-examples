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

LineCamera::LineCamera(BeltLine& line) : line_(line), figure_(line.settings().robots.front().object.urdf, line.settings().robots.front().object.packages) {
  for (const auto& [name, v] : line.values()["views"].as_object()) {
    auto& camera = fixed_[name];
    camera.width = 1600, camera.height = 900;
    camera.set_fov(v["fov"].as_double() * 3.14159265358979 / 180.0);
    camera.world_from_optical = render::Pose::scale_free_look(point(v["from"]), point(v["to"]));
  }
  for (const auto& robot : line.robots()) {
    for (const auto& [name, values] : line.values()["cameras"].as_object()) mounted_.emplace(robot->body().name + "_" + name, std::pair{robot.get(), LinkCamera(values)});
  }
  if (const auto& light = line.settings().lighting; light.key) light_.key = static_cast<float>(*light.key);
  if (const auto& light = line.settings().lighting; light.fill) light_.fill = static_cast<float>(*light.fill);
}

std::vector<std::string> LineCamera::views() const {
  std::vector<std::string> out;
  for (const auto& [name, camera] : fixed_) out.push_back(name);
  for (const auto& [name, camera] : mounted_) out.push_back(name);
  return out;
}

render::Camera LineCamera::camera(const std::string& view) const {
  if (const auto found = fixed_.find(view); found != fixed_.end()) return found->second;
  const auto found = mounted_.find(view);
  if (found == mounted_.end()) throw std::runtime_error("no view named " + view);
  const auto& [robot, camera] = found->second;
  return camera.at(figure_.links(robot->base(), robot->body().joint_positions()).at(camera.link()));
}

void LineCamera::take(const std::string& view, const std::string& file, std::vector<render::Instance> more) const {
  auto instances = std::move(more);
  render::add_basic_world_instances(line_.world(), instances);
  for (const auto& robot : line_.robots()) figure_.add_instances(robot->base(), robot->body().joint_positions(), instances);
  render::Frame frame;
  render::RenderOptions options;
  options.vignette = 0.0F;
  render::render_camera(camera(view), instances, light_, frame, options);
  const QImage image(frame.rgb.data(), frame.width, frame.height, frame.width * 3, QImage::Format_RGB888);
  if (!image.save(QString::fromStdString(file))) throw std::runtime_error("cannot write " + file);
}

}  // namespace openarm_recycling
