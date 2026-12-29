// 학습 그림 생성기: 장면을 만들고, 로봇의 카메라로 찍어, 그림 (PNG) 과 정답 (labels.jsonl, 한 줄에 한 장) 을 쓴다.
//   data_make <data.yaml> --urdf arm.urdf --package openarm_description=DIR --out DIR --count 24 --seed 1
//   --items test_new: 설정의 items 에서 files · prints 를 그 이름의 것으로 바꾸고, 지어낸 모양은 쓰지 않는다
// 렌즈 · 센서 · JPEG 는 make.py 가 입힌다. 값은 모두 data.yaml 에
#include <QGuiApplication>

#include <cstdio>
#include <filesystem>
#include <map>
#include <optional>

#include "camera/camera_rig.hpp"
#include "output/picture_writer.hpp"
#include "robot/arm_poses.hpp"
#include "scene/belt_scene.hpp"
#include "srf_engine/util/args.hpp"
#include "srf_engine/util/yaml.hpp"

using namespace openarm_recycling;
using namespace openarm_recycling::data_make;
using srf_engine::Json;
using srf_simulator::render::Pose;

namespace {

std::string camera_for(const Json& cameras, Dice& dice) {
  double total = 0.0, at = 0.0;
  for (const auto& [name, c] : cameras.as_object()) total += c["share"].as_double();
  const double drawn = dice.range(0.0, total);
  for (const auto& [name, c] : cameras.as_object()) if (drawn < (at += c["share"].as_double())) return name;
  return cameras.as_object().back().first;
}

// 몸의 색은 하나로: 진짜의 색을 외우지 않게
void add_robot(const RobotFigure& robot, const Pose& base, const RobotFigure::Joints& joints, double shade, std::vector<srf_simulator::render::Instance>& out) {
  const std::size_t from = out.size();
  const auto grey = static_cast<float>(shade);
  robot.add_instances(base, joints, out);
  for (std::size_t i = from; i < out.size(); ++i) out[i].material.color = {grey, grey, grey}, out[i].id = kRobot;
}

int run(const srf_engine::Args& args) {
  const auto files = args.positional();
  const std::string out = args.get("--out"), urdf = args.get("--urdf"), other_items = args.get("--items");
  const int count = args.get("--count", 0);
  const std::uint32_t seed = args.get("--seed", 0U);
  std::map<std::string, std::string> packages;
  for (const auto& one : args.values("--package")) packages[one.substr(0, one.find('='))] = one.substr(one.find('=') + 1);
  if (files.size() != 1 || out.empty() || urdf.empty() || count < 1 || !args.unknown().empty()) {
    std::fprintf(stderr, "usage: %s <data.yaml> --urdf FILE --package NAME=DIR --out DIR --count N --seed N [--items test_new]\n", args.program().c_str());
    return 2;
  }
  const std::string file = std::filesystem::absolute(files[0]).string();  // ./ 로 적은 그림도 온전한 경로로: 상대 경로면 렌더러가 제 그림 폴더에서 찾는다
  const Json config = srf_engine::yaml::load(file);
  const auto paths = srf_simulator::with_simulator_package({{}, std::filesystem::path(file).parent_path().string()});
  const auto beside = [&](const char* name) { return srf_engine::yaml::resolve_path(config[name].as_string(), file, paths); };  // 이 파일 옆의 파일
  const LineWorld world(beside("world"), "", paths);
  const Json line = srf_engine::yaml::load(beside("line"));
  const double top = line["belt"]["top"].as_double();
  Json items = srf_engine::yaml::load(beside("items"));
  if (!other_items.empty()) {
    const Json& other = items[other_items];
    for (const auto& [name, list] : other["files"].as_object()) items["kinds"][name]["files"] = list, items["kinds"][name]["made"] = Json::object();
    items["prints"] = other["prints"];
  }
  const ItemShop shop(items, beside("items"), paths, std::filesystem::path(out) / "prints");
  const RobotFigure robot(urdf, packages);
  const ArmPoses arms(robot, config["robot"], top);
  const CameraRig rig(config["cameras"], line["cameras"], config["light"]);
  const auto& stands = config["robot"]["stands"].as_array();

  PictureWriter writer(out);
  const int views = static_cast<int>(config["views"].as_int());
  for (std::uint32_t scene_at = 0; writer.written() < count; ++scene_at) {
    const std::uint32_t scene_seed = seed * 1000 + scene_at;
    Dice dice(scene_seed);
    const std::size_t mine = dice.index(stands.size());  // 이 장면을 보는 로봇
    const auto& raise = config["robot"]["raise"].as_array();
    const double raised = dice.range(0.0, 1.0), up = raise.at(0).as_double() + raised * (raise.at(1).as_double() - raise.at(0).as_double());
    LineWorld raised_world = world;
    raised_world.raise_robots(up);
    const BeltScene scene(config, std::move(raised_world), shop, paths, top, stands[mine].as_array().at(0).as_double(), dice);
    for (int view = 0; view < views && writer.written() < count; ++view) {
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
          const auto joints = arms.pose(base, scene.things(), i == mine ? looking : "", dice);
          if (!joints) break;
          add_robot(robot, base, *joints, dice.range(config["robot"]["shade"]), robots);
          if (i == mine) shot = rig.aim(camera, robot, base, *joints, raised, dice);
        }
        if (shot) picture = rig.take(*shot, scene, robots);
      }
      if (picture.rgb.empty()) throw std::runtime_error("no arm pose found for " + camera + " (scene " + std::to_string(scene_seed) + "): raise robot.attempts");
      Json values = Json::object();
      values["seed"] = static_cast<std::int64_t>(scene_seed), values["belt_speed"] = scene.speed(), values["exposure"] = shot->exposure, values["raised"] = up;
      writer.write(*shot, picture, values);
    }
  }
  std::printf("%d pictures, drawn by %s\n", writer.written(), rig.backend().c_str());
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  qputenv("QT_QPA_PLATFORM", "offscreen");
  const QGuiApplication application(argc, argv);  // 겉그림의 글꼴
  try {
    return run(srf_engine::Args(argc, argv));
  } catch (const std::exception& error) {
    std::fprintf(stderr, "data_make: %s\n", error.what());
    return 1;
  }
}
