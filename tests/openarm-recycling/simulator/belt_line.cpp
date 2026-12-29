#include "belt_line.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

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
    : paths_(srf_simulator::with_simulator_package(config.paths())),
      settings_(load(options.world_file, options.layout, paths_)),
      world_(settings_, srf_simulator::robots::make_robot),
      simulator_(world_),
      feeder_(config.config("line").value(), paths_, options.seed),
      counter_(config.config("line").value()) {
  const auto arms = config.config("arms").value();
  const std::string urdf = openarm::text_of(arms, "urdf", config.packages());
  check_ = std::make_unique<const openarm::ArmCheck>(arms, config.packages());
  for (const auto& robot : settings_.robots) {
    srf_engine::Context::Options app;
    app.name = app.network.name = robot.object.name;
    app.packages = config.packages();
    app.network.host = options.host;
    app.network.port = static_cast<std::uint16_t>(options.port + static_cast<int>(robots_.size()));
    app.network.announce = options.host != "127.0.0.1";  // 밖에서 못 붙는 문은 밖에 알리지 않는다
    config.add_network(app.network);
    app.time_source = std::make_shared<srf_engine::SimulatedTimeSource>();
    robots_.push_back(std::make_unique<RobotStation>(simulator_, dynamic_cast<srf_simulator::robots::ArmRobot&>(*world_.find(robot.object.name)), arms, urdf, *check_, std::move(app)));
  }
  simulator_.runner().add_listener([this](srf_simulator::World& world) {
    feeder_.update(world);
    counter_.update(world, feeder_.items());
  });
}

BeltLine::~BeltLine() { simulator_.stop(); }  // 노드들보다 먼저

void BeltLine::run(double seconds) {
  auto& runner = simulator_.runner();
  for (int i = 0; i < static_cast<int>(std::lround(seconds / runner.dt())); ++i) runner.step_once();
}

}  // namespace openarm_recycling
