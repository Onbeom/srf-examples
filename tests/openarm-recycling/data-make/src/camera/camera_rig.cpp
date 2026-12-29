#include "camera/camera_rig.hpp"

#include <algorithm>
#include <cmath>
#include <map>

#include "srf_simulator/render/gpu_renderer.hpp"

namespace openarm_recycling::data_make {

using srf_engine::Json;
using srf_simulator::render::Frame;
using srf_simulator::render::Instance;
using srf_simulator::render::Pose;
using srf_simulator::render::Vec3;

namespace {
constexpr double kDegree = 3.14159265358979 / 180.0;
}

Shot CameraRig::aim(const std::string& camera, const OpenArm& robot, const Pose& base, const OpenArm::Joints& joints, double raised, Dice& dice) const {
  const Json& c = cameras_[camera];
  Shot shot;
  shot.camera = camera;
  shot.lens.width = static_cast<int>(c["width"].as_int()), shot.lens.height = static_cast<int>(c["height"].as_int());
  shot.lens.fx = c["fx"].as_double(), shot.lens.fy = c["fy"].as_double(), shot.lens.cx = c["cx"].as_double(), shot.lens.cy = c["cy"].as_double();
  shot.lens.near = 0.02;
  const double off = c["pose_error"]["m"].as_double(), turn = c["pose_error"]["deg"].as_double() * kDegree;
  const auto& tilts = c["tilt_deg"].as_array();
  const double tilt = tilts.at(0).as_double() + raised * (tilts.at(1).as_double() - tilts.at(0).as_double());
  const auto wobble = [&](double most) { return dice.range(-most, most); };
  const Pose error = Pose::rpy({wobble(off), wobble(off), wobble(off)}, {wobble(turn), tilt * kDegree + wobble(turn), wobble(turn)});
  // 링크 (x 앞 · y 왼쪽 · z 위) → 색 센서의 자리 → 광학 좌표 (z 앞 · x 오른쪽 · y 아래)
  shot.lens.world_from_optical = robot.link(base, joints, c["link"].as_string()) * error * Pose::rpy({0.0, c["color_y"].as_double(), 0.0}, {-90 * kDegree, 0.0, -90 * kDegree});
  shot.light = lighting(dice);
  shot.exposure = dice.range(c["exposure"]);
  return shot;
}

srf_simulator::render::Lighting CameraRig::lighting(Dice& dice) const {
  srf_simulator::render::Lighting out;
  const double dim = std::exp(dice.range(light_["dim"])), warm = dice.range(light_["warm"]), ambient = dice.range(light_["ambient"]) * dim;
  out.key = static_cast<float>(dice.range(light_["key"]) * std::min(dim, 1.6));
  out.key_direction = {dice.range(-0.8, 0.8), dice.range(-0.8, 0.8), -1.0};
  for (auto* side : {&out.sky, &out.ground}) {
    (*side)[0] *= static_cast<float>(ambient * (1.0 + warm)), (*side)[1] *= static_cast<float>(ambient), (*side)[2] *= static_cast<float>(ambient * (1.0 - warm));
  }
  const double wall = dice.range(light_["background"]);
  for (float& channel : out.background) channel = static_cast<float>(wall * dice.range(0.8, 1.0));
  return out;
}

void CameraRig::draw(const Shot& shot, const std::vector<Instance>& instances, Frame& frame, bool ids) const {
  srf_simulator::render::RenderOptions options;
  options.ids = ids, options.vignette = 0.0F;  // 렌즈 · 센서는 make.py 가 입힌다
  backend_ = srf_simulator::render::render_camera(shot.lens, instances, shot.light, frame, options);
}

int CameraRig::whole(const Shot& shot, const std::vector<Instance>& thing, int id) const {
  Frame alone;
  draw(shot, thing, alone, true);
  const auto w = static_cast<std::size_t>(alone.width);
  bool leaves = false;
  for (std::size_t i = 0; i < alone.ids.size() && !leaves; ++i) leaves = alone.ids[i] == id && (i < w || i + w >= alone.ids.size() || i % w == 0 || i % w == w - 1);
  if (leaves) {
    Shot wide = shot;
    wide.lens.cx += wide.lens.width, wide.lens.cy += wide.lens.height, wide.lens.width *= 3, wide.lens.height *= 3;
    draw(wide, thing, alone, true);
  }
  return static_cast<int>(std::count(alone.ids.begin(), alone.ids.end(), id));
}

Picture CameraRig::take(const Shot& shot, const BeltScene& scene, const std::vector<Instance>& robots) const {
  // 번호는 속이 비치지 않게 그린 것에서: 그리는 쪽은 맑은 곳 (병의 몸통) 에 뒤의 것의 번호를 남긴다
  auto solid = scene.instances();
  solid.insert(solid.end(), robots.begin(), robots.end());
  for (auto& instance : solid) if (instance.material.see_through) instance.material.opacity = 1.0F, instance.material.see_through = false;
  Frame frame;
  draw(shot, solid, frame, true);
  Picture picture{frame.width, frame.height, {}, {}, {}};
  if (static_cast<double>(std::count(frame.ids.begin(), frame.ids.end(), kRobot)) > cameras_[shot.camera]["cover"].as_double() * static_cast<double>(frame.ids.size())) return picture;

  // 벨트가 흐른 만큼 옮겨 여러 번 그려 섞는다: 서 있는 틀 · 로봇은 번지지 않는다. 정답은 노출의 한가운데
  const double moved = scene.speed() * shot.exposure, near = std::max(0.1, shot.lens.world_from_optical.t.z - 0.95);
  const int steps = std::min(9, static_cast<int>(shot.lens.fx * moved / near / 1.5) / 2 * 2 + 1);
  std::vector<float> sum(frame.rgb.size(), 0.0F);
  Frame color;
  for (int i = 0; i < steps; ++i) {
    auto now = scene.shifted(steps == 1 ? 0.0 : moved * (static_cast<double>(i) / (steps - 1) - 0.5));
    now.insert(now.end(), robots.begin(), robots.end());
    draw(shot, now, color, false);
    for (std::size_t k = 0; k < sum.size(); ++k) sum[k] += color.rgb[k];
  }
  for (const float value : sum) picture.rgb.push_back(static_cast<std::uint8_t>(value / static_cast<float>(steps) + 0.5F));

  std::map<int, Seen> seen;
  for (int y = 0; y < frame.height; ++y) {
    for (int x = 0; x < frame.width; ++x) {
      const int id = frame.ids[static_cast<std::size_t>(y) * static_cast<std::size_t>(frame.width) + static_cast<std::size_t>(x)];
      if (id <= kRobot) continue;
      auto [it, fresh] = seen.try_emplace(id, Seen{nullptr, x, y, x + 1, y + 1, 0, 0, false});
      Seen& one = it->second;
      one.x0 = std::min(one.x0, x), one.x1 = std::max(one.x1, x + 1), one.y0 = std::min(one.y0, y), one.y1 = std::max(one.y1, y + 1), ++one.pixels;
    }
  }
  std::map<int, std::uint8_t> number;
  for (const auto& thing : scene.things()) {
    const auto it = seen.find(thing.id);
    if (it == seen.end()) continue;
    Seen& one = it->second;
    std::vector<Instance> self;
    for (const auto& instance : solid) if (instance.id == thing.id) self.push_back(instance);
    one.whole = std::max(one.pixels, whole(shot, self, thing.id));
    one.thing = &thing, one.cut = one.x0 == 0 || one.y0 == 0 || one.x1 == frame.width || one.y1 == frame.height;
    picture.seen.push_back(one);
    number[thing.id] = static_cast<std::uint8_t>(picture.seen.size());
  }
  for (const int id : frame.ids) {
    const auto it = number.find(id);
    picture.mask.push_back(it == number.end() ? std::uint8_t{0} : it->second);
  }
  return picture;
}

}  // namespace openarm_recycling::data_make
