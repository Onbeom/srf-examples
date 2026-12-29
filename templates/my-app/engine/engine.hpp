#pragma once
// Every node of the app. real/ and simulator/ run this same engine: only the devices differ
#include <memory>
#include <string>
#include <vector>

#include "srf_control/control_manager.hpp"
#include "srf_engine/context.hpp"
#include "srf_engine/node.hpp"

namespace opencr_srf {
class OpenCrBaseHardware;
}
namespace lds03_srf {
class LdsBaseHardware;
}

namespace my_app {

struct EngineOptions {
  std::string robot_description;    // URDF text
  double wheel_radius = 0.033;      // m
  double wheel_separation = 0.287;  // m
  std::string maps_directory;
};

class Engine {
 public:
  Engine(srf_engine::Context& context, opencr_srf::OpenCrBaseHardware& opencr, lds03_srf::LdsBaseHardware& lidar, const EngineOptions& options);
  ~Engine();
  void start();  // runs the sensor and control loops. Throws std::runtime_error when it cannot
  void stop();

 private:
  srf_engine::Context& context_;
  srf_control::ControlManager controls_;  // before the nodes: they detach from it when they go
  std::vector<std::unique_ptr<srf_engine::Node>> nodes_;
  bool started_ = false;
};

}  // namespace my_app
