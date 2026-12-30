#include "camera/scene_eye.hpp"

#include <chrono>
#include <future>
#include <utility>

#include "srf_simulator/render/gpu_renderer.hpp"
#include "srf_simulator/render/scene_source.hpp"
#include "srf_simulator/runner.hpp"

namespace openarm_recycling {

namespace render = srf_simulator::render;

std::optional<SceneEye::Scene> SceneEye::look() const {
  auto taken = std::make_shared<std::promise<Scene>>();
  auto scene = taken->get_future();
  simulator_.runner().post([this, taken](srf_simulator::World& world) {
    Scene now;
    render::add_basic_world_instances(world, now.instances);
    for (const auto& robot : robots_) figure_.add_instances(robot->base(), robot->body().joint_positions(), now.instances);
    now.links = figure_.links(robot_.base(), robot_.body().joint_positions());
    now.camera = camera_.at(now.links.at(camera_.link()));
    now.items = known_.items();
    now.time = world.time();
    taken->set_value(std::move(now));
  });
  if (scene.wait_for(std::chrono::seconds(1)) != std::future_status::ready) return std::nullopt;
  return scene.get();
}

render::Frame SceneEye::draw(const Scene& scene, const render::Lighting& light) {
  render::Frame frame;
  render::RenderOptions options;
  options.vignette = 0.0F;  // 학습 그림 (data-make) 과 같게
  render::render_camera(scene.camera, scene.instances, light, frame, options);
  return frame;
}

}  // namespace openarm_recycling
