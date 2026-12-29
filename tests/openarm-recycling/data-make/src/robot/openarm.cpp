#include "robot/openarm.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace openarm_recycling::data_make {

using srf_engine::Json;
using srf_simulator::render::Pose;
using srf_simulator::render::Vec3;

namespace {

srf_engine::UrdfRobot read(const std::string& path) {
  std::ifstream file(path);
  std::stringstream text;
  if (!(text << file.rdbuf())) throw std::runtime_error("cannot read " + path);
  return srf_engine::parse_urdf(text.str());
}

bool within(double value, const Json& pair) { return value >= pair.as_array().at(0).as_double() && value <= pair.as_array().at(1).as_double(); }

std::string link_of(const std::string& side, const std::string& name) { return "openarm_" + side + "_" + name; }

const std::vector<std::string> kArm{"link3", "link4", "link5", "link6", "link7", "hand", "hand_tcp"};

}  // namespace

OpenArm::OpenArm(const std::string& urdf, const std::map<std::string, std::string>& packages, const Json& config) : config_(config), robot_(read(urdf)), mesh_(urdf, packages) {}

std::optional<OpenArm::Joints> OpenArm::pose(const Pose& base, const std::vector<Thing>& things, const std::string& looking, Dice& dice) const {
  Joints out;
  for (const std::string side : {"left", "right"}) {
    const bool eye = side == looking, work = dice.chance(config_["working"]), at_item = dice.chance(config_["at_item"]);
    bool found = false;
    for (int attempt = 0; attempt < static_cast<int>(config_["attempts"].as_int()) && !found; ++attempt) {
      Joints arm = out;
      for (const auto& joint : robot_.joints)
        if (joint.movable() && joint.name.starts_with(link_of(side, ""))) arm[joint.name] = dice.range(joint.lower, joint.upper);
      arm[link_of(side, "finger_joint2")] = arm[link_of(side, "finger_joint1")];  // 두 손가락은 같이 움직인다
      const Poses poses = srf_simulator::render::forward_kinematics(robot_, base, arm);
      if (!clear(poses, side, things)) continue;
      found = eye ? looks(poses, side, base.t.x, things, at_item) : work ? working(poses, side, base.t.x) : resting(poses, side);
      if (found && !out.empty()) {  // 두 손이 겹치지 않는다
        const Vec3 a = poses.at(link_of("left", "hand")).t, b = poses.at(link_of("right", "hand")).t;
        found = std::hypot(a.x - b.x, a.y - b.y, a.z - b.z) > config_["hands_apart"].as_double();
      }
      if (found) out = std::move(arm);
    }
    if (!found) return std::nullopt;
  }
  return out;
}

bool OpenArm::clear(const Poses& poses, const std::string& side, const std::vector<Thing>& things) const {
  const Json& belt = config_["belt"];
  const double top = belt["top"].as_double(), edge = belt["edge"].as_double(), gap = belt["gap"].as_double(), touch = config_["touch"].as_double();
  for (const auto& name : kArm) {
    const Vec3 p = poses.at(link_of(side, name)).t;
    if (p.y > edge && p.z < top + (name == "hand_tcp" ? 0.02 : gap)) return false;
    if (name != "hand" && name != "hand_tcp") continue;
    for (const auto& thing : things) {
      const Vec3 d{p.x - thing.center.x, p.y - thing.center.y, p.z - thing.center.z};
      const double along = std::clamp(d.x * thing.axis.x + d.y * thing.axis.y + d.z * thing.axis.z, -thing.height / 2, thing.height / 2);
      if (std::hypot(d.x - along * thing.axis.x, d.y - along * thing.axis.y, d.z - along * thing.axis.z) < thing.radius + touch) return false;
    }
  }
  return true;
}

bool OpenArm::working(const Poses& poses, const std::string& side, double x) const {
  const Vec3 tip = poses.at(link_of(side, "hand_tcp")).t;
  const Json& work = config_["work"];
  return within(tip.x - x, work["x"]) && within(tip.y, work["y"]) && within(tip.z, work["z"]);
}

bool OpenArm::resting(const Poses& poses, const std::string& side) const {
  return std::all_of(kArm.begin(), kArm.end(), [&](const std::string& name) { return poses.at(link_of(side, name)).t.y < config_["belt"]["edge"].as_double(); });
}

bool OpenArm::looks(const Poses& poses, const std::string& side, double x, const std::vector<Thing>& things, bool at_item) const {
  const Pose& camera = poses.at(link_of(side, "camera_link"));
  const Vec3 ahead = camera.rotate({1, 0, 0});
  const Json& look = config_["look"];
  if (ahead.z > -look["down"].as_double()) return false;
  const double distance = (camera.t.z - config_["belt"]["top"].as_double()) / -ahead.z;
  const Vec3 seen{camera.t.x + ahead.x * distance, camera.t.y + ahead.y * distance, 0.0};
  if (!within(distance, look["distance"]) || !within(seen.x - x, look["x"]) || !within(seen.y, look["y"])) return false;
  const auto reachable = [&](const Thing& t) { return within(t.center.x - x, look["x"]) && within(t.center.y, look["y"]); };
  return !at_item || std::none_of(things.begin(), things.end(), reachable) || std::any_of(things.begin(), things.end(), [&](const Thing& t) { return std::hypot(t.center.x - seen.x, t.center.y - seen.y) < look["near"].as_double(); });
}

Pose OpenArm::link(const Pose& base, const Joints& joints, const std::string& name) const { return srf_simulator::render::forward_kinematics(robot_, base, joints).at(name); }

void OpenArm::add_instances(const Pose& base, const Joints& joints, std::vector<srf_simulator::render::Instance>& out, Dice& dice) const {
  const std::size_t from = out.size();
  const float shade = static_cast<float>(dice.range(config_["shade"]));
  mesh_.add_instances(srf_engine::msgs::Pose2D{}, joints, out);  // 바닥에 선 자세만 받는다: 받침대 위로는 여기서 옮긴다
  for (std::size_t i = from; i < out.size(); ++i) out[i].pose = base * out[i].pose, out[i].material.color = {shade, shade, shade}, out[i].id = 0;
}

}  // namespace openarm_recycling::data_make
