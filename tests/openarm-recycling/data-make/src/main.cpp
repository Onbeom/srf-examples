// 학습 그림 생성기: 장면을 만들고, 로봇의 카메라로 찍어, 그림 (PNG) 과 정답 (labels.jsonl, 한 줄에 한 장) 을 쓴다.
//   data_make <data.yaml> --urdf arm.urdf --package openarm_description=DIR --out DIR --count 24 --seed 1
// 렌즈 · 센서 · JPEG 는 make.py 가 입힌다. 값은 모두 data.yaml 에
#include <QImage>

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>

#include "belt_scene.hpp"
#include "camera_rig.hpp"
#include "openarm.hpp"
#include "srf_engine/util/args.hpp"
#include "srf_engine/util/yaml.hpp"

using namespace openarm_recycling::data_make;
using srf_engine::Json;
using srf_simulator::render::Pose;
using srf_simulator::render::Vec3;

namespace {

Json list(const Vec3& v) {
  Json out = Json::array();
  for (const double x : {v.x, v.y, v.z}) out.push(std::round(x * 1e5) / 1e5);
  return out;
}

// 누운 물건의 긴 축이 화면에서 놓인 각 (도, x 축에서 아래로 +, -90 … 90). 카메라를 향해 있어 짧게 보이면 없다
Json axis_deg(const srf_simulator::render::Camera& lens, const Thing& thing) {
  double u[2], v[2];
  for (const int end : {0, 1}) {
    const double k = (end == 0 ? -0.5 : 0.5) * thing.height;
    const Pose& eye = lens.world_from_optical;
    const Vec3 d{thing.center.x + k * thing.axis.x - eye.t.x, thing.center.y + k * thing.axis.y - eye.t.y, thing.center.z + k * thing.axis.z - eye.t.z};
    double p[3];
    for (std::size_t c = 0; c < 3; ++c) p[c] = eye.r[0][c] * d.x + eye.r[1][c] * d.y + eye.r[2][c] * d.z;
    if (p[2] < 0.02) return {};
    u[end] = lens.fx * p[0] / p[2], v[end] = lens.fy * p[1] / p[2];
  }
  const double du = u[1] - u[0], dv = v[1] - v[0];
  if (std::hypot(du, dv) < 6.0) return {};
  double angle = std::atan2(dv, du) * 180.0 / 3.14159265358979;
  if (angle > 90.0) angle -= 180.0;
  if (angle <= -90.0) angle += 180.0;
  return std::round(angle * 100) / 100;
}

// 한 장의 정답. objects 의 칸 이름은 rl_recycling 의 labels.jsonl 과 같다: variant 가 검출기의 종류
Json label_of(const std::string& image, const Shot& shot, const Picture& picture, std::uint32_t seed, double speed, double raised) {
  const auto& lens = shot.lens;
  Json label = Json::object(), camera = Json::object(), pose = Json::object(), turn = Json::array(), objects = Json::array(), scene = Json::object();
  for (const auto& row : lens.world_from_optical.r) for (const double x : row) turn.push(std::round(x * 1e6) / 1e6);
  pose["t"] = list(lens.world_from_optical.t), pose["r"] = turn;
  camera["name"] = shot.camera, camera["fx"] = lens.fx, camera["fy"] = lens.fy, camera["cx"] = lens.cx, camera["cy"] = lens.cy, camera["world_from_optical"] = pose;
  scene["seed"] = static_cast<std::int64_t>(seed), scene["belt_speed"] = speed, scene["exposure"] = shot.exposure, scene["raised"] = raised;
  for (const auto& one : picture.seen) {
    const Thing& thing = *one.thing;
    const Vec3 d{thing.center.x - lens.world_from_optical.t.x, thing.center.y - lens.world_from_optical.t.y, thing.center.z - lens.world_from_optical.t.z};
    Json box = Json::array(), object = Json::object();
    for (const int x : {one.x0, one.y0, one.x1, one.y1}) box.push(x);
    object["variant"] = thing.kind, object["item"] = thing.variant, object["crushed"] = thing.crushed, object["visible"] = one.pixels >= 40, object["bbox"] = box;
    object["pixels"] = one.pixels, object["visible_ratio"] = std::round(1000.0 * one.pixels / std::max(one.whole, 1)) / 1000, object["truncated"] = one.cut;
    object["lying"] = thing.lying(), object["axis_deg"] = thing.kind == "other" || !thing.lying() ? Json() : axis_deg(lens, thing);
    object["center"] = list(thing.center), object["axis"] = list(thing.axis), object["distance"] = std::round(std::hypot(d.x, d.y, d.z) * 1000) / 1000;
    objects.push(object);
  }
  label["image"] = image, label["width"] = picture.width, label["height"] = picture.height, label["camera"] = camera, label["scene"] = scene, label["objects"] = objects, label["markers"] = Json::array();
  return label;
}

std::string camera_for(const Json& cameras, Dice& dice) {
  double total = 0.0, at = 0.0;
  for (const auto& [name, c] : cameras.as_object()) total += c["share"].as_double();
  const double drawn = dice.range(0.0, total);
  for (const auto& [name, c] : cameras.as_object()) if (drawn < (at += c["share"].as_double())) return name;
  return cameras.as_object().back().first;
}

int run(const srf_engine::Args& args) {
  const auto files = args.positional();
  const std::string out = args.get("--out"), urdf = args.get("--urdf");
  const int count = args.get("--count", 0);
  const std::uint32_t seed = args.get("--seed", 0U);
  std::map<std::string, std::string> packages;
  for (const auto& one : args.values("--package")) packages[one.substr(0, one.find('='))] = one.substr(one.find('=') + 1);
  if (files.size() != 1 || out.empty() || urdf.empty() || count < 1 || !args.unknown().empty()) {
    std::fprintf(stderr, "usage: %s <data.yaml> --urdf FILE --package NAME=DIR --out DIR --count N --seed N\n", args.program().c_str());
    return 2;
  }
  const Json config = srf_engine::yaml::load(files[0]);
  const auto paths = srf_simulator::with_simulator_package({{}, std::filesystem::absolute(files[0]).parent_path().string()});
  const auto world = srf_simulator::WorldConfig::load(srf_engine::yaml::resolve_path(config["world"].as_string(), files[0], paths), paths);
  const ItemShop shop(config["items"], files[0], paths);
  const OpenArm robot(urdf, packages, config["robot"]);
  const CameraRig rig(config["cameras"], config["light"]);
  const auto& stands = config["robot"]["stands"].as_array();

  std::filesystem::create_directories(std::filesystem::path(out) / "images");
  std::ofstream labels(std::filesystem::path(out) / "labels.jsonl");
  const int views = static_cast<int>(config["views"].as_int());
  int made = 0;
  for (std::uint32_t scene_at = 0; made < count; ++scene_at) {
    const std::uint32_t scene_seed = seed * 1000 + scene_at;
    Dice dice(scene_seed);
    const std::size_t mine = dice.index(stands.size());  // 이 장면을 보는 로봇
    const auto& raise = config["robot"]["raise"].as_array();
    const double raised = dice.range(0.0, 1.0), up = raise.at(0).as_double() + raised * (raise.at(1).as_double() - raise.at(0).as_double());
    const BeltScene scene(config, world, shop, paths, stands[mine].as_array().at(0).as_double(), up, dice);
    for (int view = 0; view < views && made < count; ++view) {
      const std::string camera = camera_for(config["cameras"], dice);
      const std::string looking = camera == "chest" ? "" : camera.substr(0, camera.find('_'));
      std::optional<Shot> shot;
      Picture picture;
      for (int again = 0; again < 40 && picture.rgb.empty(); ++again) {
        std::vector<srf_simulator::render::Instance> robots;
        shot.reset();
        for (std::size_t i = 0; i < stands.size(); ++i) {
          const auto& at = stands[i].as_array();
          const Pose base = Pose::rpy({at.at(0).as_double(), at.at(1).as_double(), up}, {0.0, 0.0, at.at(2).as_double()});
          const auto joints = robot.pose(base, scene.things(), i == mine ? looking : "", dice);
          if (!joints) break;
          robot.add_instances(base, *joints, robots, dice);
          if (i == mine) shot = rig.aim(camera, robot, base, *joints, raised, dice);
        }
        if (shot) picture = rig.take(*shot, scene, robots);
      }
      if (picture.rgb.empty()) throw std::runtime_error("no arm pose found for " + camera + " (scene " + std::to_string(scene_seed) + "): raise robot.attempts");
      char name[32];
      std::snprintf(name, sizeof(name), "images/%06d.png", ++made);
      const QImage image(picture.rgb.data(), picture.width, picture.height, picture.width * 3, QImage::Format_RGB888);
      if (!image.save(QString::fromStdString((std::filesystem::path(out) / name).string()))) throw std::runtime_error(std::string("cannot write ") + name);
      labels << label_of(name, *shot, picture, scene_seed, scene.speed(), up).dump() << "\n";
    }
  }
  if (!labels.flush()) throw std::runtime_error("cannot write labels.jsonl");
  std::printf("%d pictures, drawn by %s\n", made, rig.backend().c_str());
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  try {
    return run(srf_engine::Args(argc, argv));
  } catch (const std::exception& error) {
    std::fprintf(stderr, "data_make: %s\n", error.what());
    return 1;
  }
}
