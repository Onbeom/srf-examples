#include "belt_line.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "obstacle_map.hpp"
#include "srf_engine/math.hpp"
#include "srf_engine/time/simulated_time_source.hpp"
#include "srf_simulator/runner.hpp"

namespace openarm_recycling {

srf_simulator::WorldConfig BeltLine::load(const std::string& file, const std::string& layout, const srf_simulator::Paths& paths) {
  auto whole = srf_simulator::WorldConfig::load(file, paths);
  if (layout.empty()) return whole;
  const auto found = std::find_if(whole.one_of.begin(), whole.one_of.end(), [&](const auto& one) { return one.name == layout; });
  if (found == whole.one_of.end()) throw std::runtime_error(file + " has no layout named " + layout);
  return *found;
}

BeltLine::BeltLine(const srf_engine::AppConfig& config, const BeltLineOptions& options)
    : config_(config),
      line_(config.config("line").value()),
      arms_(config.config("arms").value()),
      paths_(srf_simulator::with_simulator_package(config.paths())),
      settings_(load(options.world_file, options.layout, paths_)),
      world_(settings_, srf_simulator::robots::make_robot),
      simulator_(world_),
      feeder_(line_, paths_, options.seed),
      counter_(line_),
      known_(line_["feed"]["top"].as_double()) {
  const std::string urdf = openarm::text_of(arms_, "urdf", config.packages());
  check_ = std::make_unique<const openarm::ArmCheck>(arms_, config.packages());
  for (const auto& robot : settings_.robots) {
    srf_engine::Context::Options app;
    app.name = app.network.name = robot.object.name;
    app.packages = config.packages();
    app.network.host = options.host;
    app.network.port = static_cast<std::uint16_t>(options.port + static_cast<int>(robots_.size()));
    app.network.announce = options.host != "127.0.0.1";  // 밖에서 못 붙는 문은 밖에 알리지 않는다
    config.add_network(app.network);
    app.time_source = std::make_shared<srf_engine::SimulatedTimeSource>();
    robots_.push_back(std::make_unique<RobotStation>(simulator_, dynamic_cast<srf_simulator::robots::ArmRobot&>(*world_.find(robot.object.name)), arms_, urdf, *check_, std::move(app)));
  }
  simulator_.runner().add_listener([this](srf_simulator::World& world) {
    feeder_.update(world);
    counter_.update(world, feeder_.items());
    known_.update(world, feeder_.items());
  });
}

BeltLine::~BeltLine() { stop(); }  // 노드들보다 먼저

void BeltLine::stop() {
  for (auto& picker : pickers_) picker->stop();
  simulator_.stop();
}

void BeltLine::set_speed(double speed) { simulator_.runner().set_speed(speed); }

void BeltLine::pick() {
  simulator_.runner().step_once();  // 물리의 모델은 첫 걸음에 생긴다: 장애물 지도가 거기서 나온다
  Belt belt{0.0, line_["feed"]["top"].as_double(), line_["rail"].as_double()};
  for (const auto& object : settings_.objects) for (const auto& part : object.objects) if (part.belt) belt.speed = part.belt->speed;
  std::map<const RobotStation*, std::vector<Bin>> bins;  // 통은 가까운 로봇의 것
  for (const auto& [name, kind] : line_["bins"].as_object()) {
    if (kind.as_string() == "other") continue;
    const auto& at = world_.find(name)->pose;
    const auto distance = [&](const auto& robot) { return std::hypot(robot->body().pose.x - at.x, robot->body().pose.y - at.y); };
    const auto& nearest = *std::min_element(robots_.begin(), robots_.end(), [&](const auto& a, const auto& b) { return distance(a) < distance(b); });
    bins[nearest.get()].push_back({name, kind.as_string(), at.x, at.y, line_["bin_top"].as_double(), {line_["bin_inside"].as_array().at(0).as_double(), line_["bin_inside"].as_array().at(1).as_double()}});
  }
  for (const auto& robot : robots_) {
    const auto& at = robot->body().pose;
    pickers_.push_back(std::make_unique<RobotPicker>(robot->context(), arms_, config_.packages(), *check_, srf_engine::msgs::Transform{{at.x, at.y, 0.0}, srf_engine::math::from_yaw(at.theta)}, obstacle_map(world_, at), robot->body().joint_positions(), belt, bins[robot.get()], known_));
    pickers_.back()->start();
  }
}

void BeltLine::run(double seconds) {
  auto& runner = simulator_.runner();
  for (int i = 0; i < static_cast<int>(std::lround(seconds / runner.dt())); ++i) runner.step_once();
}

}  // namespace openarm_recycling
