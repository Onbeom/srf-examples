#include "viz/web/arm_teleop_rpc.hpp"

#include <string>
#include <utility>
#include <vector>

namespace openarm {
namespace {

using srf_engine::Json;

Json answered(const std::string& error) {
  auto reply = Json::object();
  if (!error.empty()) reply["error"] = error;
  return reply;
}

Json answered(const ArmTeleop::Answer& answer) {
  auto reply = answered(answer.error);
  if (answer.taken) reply["taken"] = true;
  return reply;
}

template <class List>
Json array(const List& list) {
  auto out = Json::array();
  for (const auto& one : list) out.push(one);
  return out;
}

template <class Map>
Json object(const Map& map) {
  auto out = Json::object();
  for (const auto& [key, value] : map) out[key] = value;
  return out;
}

srf_manipulation::Pose pose(const Json& values) {  // 숫자가 아닌 것은 뺀다: null 은 0 으로 읽힌다
  srf_manipulation::Pose out;
  if (!values.is_object()) return out;
  for (const auto& [joint, value] : values.as_object()) if (value.is_number()) out[joint] = value.as_double();
  return out;
}

}  // namespace

void ArmTeleopRpc::add_to(srf_viz::web::WebRpc& rpc) {
  using Notify = srf_viz::web::WebRpc::Notify;
  rpc.add("openarm/start", [this](const Json&, const Notify&) { return start(); });
  rpc.add("openarm/move", [this](const Json& params, const Notify&) { return move(params); });
  rpc.add("openarm/plan", [this](const Json& params, const Notify&) { return plan(params); }, true);  // 몇 초 걸릴 수 있다: 멈추기가 기다리지 않게
  rpc.add("openarm/execute", [this](const Json& params, const Notify&) { return execute(params); });
  rpc.add("openarm/alive", [this](const Json& params, const Notify&) { return alive(params); });
  rpc.add("openarm/torque", [this](const Json& params, const Notify&) { return torque(params); }, true);
  rpc.add("openarm/stop", [this](const Json&, const Notify&) { return answered(teleop_.stop()); });
}

Json ArmTeleopRpc::start() {
  const auto drive = teleop_.start();
  auto reply = Json::object(), controllers = Json::object();
  for (const auto& [name, joints] : drive.controllers) controllers[name] = array(joints);
  reply["token"] = drive.token;
  reply["controllers"] = controllers;
  return reply;
}

Json ArmTeleopRpc::move(const Json& params) {
  std::vector<double> positions;
  for (const auto& position : params["positions"].as_array()) {
    if (!position.is_number()) return answered("a joint has no position");  // null 은 0 으로 읽힌다: 그 관절이 0 으로 간다
    positions.push_back(position.as_double());
  }
  return answered(teleop_.move(params["token"].as_int(), params["controller"].as_string(), std::move(positions), params["seconds"].as_double()));
}

Json ArmTeleopRpc::plan(const Json& params) {
  const auto plan = teleop_.plan(pose(params["start"]), pose(params["goal"]), params["planner"].as_string());
  if (!plan.error.empty()) return answered(plan.error);
  auto reply = Json::object(), times = Json::array(), points = Json::array();
  for (const auto& point : plan.trajectory.points) times.push(point.time_from_start), points.push(array(point.positions));
  reply["plan"] = plan.id;
  reply["controller"] = plan.controller;
  reply["joints"] = array(plan.trajectory.joint_names);
  reply["seconds"] = plan.trajectory.points.back().time_from_start;
  reply["straight"] = plan.straight;
  reply["times"] = times;
  reply["points"] = points;
  return reply;
}

Json ArmTeleopRpc::execute(const Json& params) { return answered(teleop_.execute(params["token"].as_int(), params["controller"].as_string(), params["plan"].as_int())); }

Json ArmTeleopRpc::alive(const Json& params) {
  const auto progress = teleop_.alive(params["token"].as_int());
  if (progress.taken) return answered(ArmTeleop::Answer{.taken = true, .error = {}});
  auto reply = Json::object();
  reply["running"] = object(progress.running);
  reply["errors"] = object(progress.errors);
  return reply;
}

Json ArmTeleopRpc::torque(const Json& params) { return answered(teleop_.torque(params["on"].as_bool(), params["joint"].is_string() ? params["joint"].as_string() : std::string())); }

}  // namespace openarm
