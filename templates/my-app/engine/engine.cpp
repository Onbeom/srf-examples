#include "engine/engine.hpp"

#include <map>
#include <stdexcept>
#include <utility>

#include "engine/nodes/nearest/nearest_node.hpp"
#include "lds03_srf/lds_base_hardware.hpp"
#include "lds03_srf/nodes/lds03_node.hpp"
#include "opencr_srf/nodes/e_stop_node.hpp"
#include "opencr_srf/nodes/opencr_node.hpp"
#include "opencr_srf/opencr_control.hpp"
#include "opencr_srf/opencr_base_hardware.hpp"
#include "srf_cartographer/nodes/cartographer_node.hpp"
#include "srf_control/nodes/controller_manager_node.hpp"
#include "srf_engine/nodes/diagnostic_aggregator_node.hpp"
#include "srf_engine/sensor/sensor_manager.hpp"
#include "srf_localization/nodes/ekf_node.hpp"
#include "srf_map/nodes/map_catalog_node.hpp"
#include "srf_map/nodes/map_saver_node.hpp"
#include "srf_map/nodes/map_server_node.hpp"
#include "srf_mux/nodes/twist_mux_node.hpp"
#include "srf_tf/nodes/robot_state_publisher_node.hpp"

namespace my_app {

namespace {
using Params = std::map<std::string, srf_engine::ParamValue>;
using Strings = std::vector<std::string>;

std::vector<bool> ekf_config(std::initializer_list<std::size_t> enabled) {
  std::vector<bool> config(15, false);
  for (const auto index : enabled) config[index] = true;
  return config;
}
}  // namespace

Engine::Engine(srf_engine::Context& context, opencr_srf::OpenCrBaseHardware& opencr, lds03_srf::LdsBaseHardware& lidar, const EngineOptions& o) : context_(context), controls_(context) {
  const auto add = [this](std::unique_ptr<srf_engine::Node> node) { nodes_.push_back(std::move(node)); };
  // Wheels and IMU: the driver, and the controllers that turn cmd_vel into wheel speeds and wheel turns into odom
  auto opencr_node = std::make_unique<opencr_srf::OpenCrNode>(context, controls_, opencr, "opencr",
      Params{{"wheel_radius", o.wheel_radius}, {"wheel_separation", o.wheel_separation}, {"imu_topic", std::string("imu")}, {"imu_frame", std::string("imu_link")}});
  auto controllers = std::make_unique<srf_control::ControllerManagerNode>(context, "controller_manager",
      Params{{"update_rate", 100.0},
             {"controller_plugins", Strings{"joint_state_broadcaster", "diff_drive_controller"}},
             {"joint_state_broadcaster.type", std::string("joint_state_broadcaster/JointStateBroadcaster")},
             {"diff_drive_controller.type", std::string("diff_drive_controller/DiffDriveController")},
             {"diff_drive_controller.wheel_separation", o.wheel_separation},
             {"diff_drive_controller.wheel_radius", o.wheel_radius},
             {"diff_drive_controller.publish_tf", false},  // odom -> base_footprint comes from the EKF
             {"diff_drive_controller.command_timeout", 0.5},
             {"diff_drive_controller.odom_publish_rate", 50.0}},
      opencr_node->control());
  controls_.set_control_hook([manager = controllers.get()](double time, double period) { manager->update(time, period); }, 0.01);
  add(std::move(controllers));
  add(std::move(opencr_node));
  add(std::make_unique<opencr_srf::EStopNode>(context, opencr));
  add(std::make_unique<srf_localization::EkfNode>(context, "ekf_filter_node",  // wheels: forward and turning speed, IMU: turning speed
      Params{{"odom0", std::string("odom")}, {"odom0_config", ekf_config({6, 11})}, {"imu0", std::string("imu")}, {"imu0_config", ekf_config({11})}, {"frequency", 50.0}, {"publish_tf", true}}));
  add(std::make_unique<srf_mux::TwistMuxNode>(context, "twist_mux",  // who may drive. Add {"navigation", ...} here when you add srf-nav
      Params{{"cmd_vel_out", std::string("cmd_vel")}, {"topics", Strings{"teleop"}}, {"teleop.topic", std::string("cmd_vel_teleop")}, {"teleop.priority", std::int64_t{100}}, {"teleop.timeout", 0.5}}));

  // Lidar, body frames, map
  add(std::make_unique<lds03_srf::Lds03Node>(context, lidar, "lds03", Params{{"topic", std::string("scan")}, {"frame_id", std::string("base_scan")}}));
  add(std::make_unique<srf_tf::RobotStatePublisherNode>(context, "robot_state_publisher", Params{{"robot_description", o.robot_description}}));
  add(std::make_unique<srf_cartographer::CartographerNode>(context, "cartographer_node", Params{{"mode", std::string("mapping")}, {"scan_topic", std::string("scan")}, {"points_topic", std::string()}}));
  add(std::make_unique<srf_map::MapServerNode>(context, "map_server", Params{{"maps_directory", o.maps_directory}}));
  add(std::make_unique<srf_map::MapSaverNode>(context, "map_saver", Params{{"maps_directory", o.maps_directory}}));
  add(std::make_unique<srf_map::MapCatalogNode>(context, "map_catalog", Params{{"maps_directory", o.maps_directory}}));
  add(std::make_unique<srf_engine::nodes::DiagnosticAggregatorNode>(context));

  add(std::make_unique<NearestNode>(context));  // your own nodes
}

Engine::~Engine() {
  stop();
  while (!nodes_.empty()) nodes_.pop_back();  // the last one made goes first
}

void Engine::start() {
  (void)context_.sensors().start();  // the rest runs even when one device is missing: diagnostics says so
  if (!controls_.start()) throw std::runtime_error("the control loop did not start");
  started_ = true;
}

void Engine::stop() {
  if (!started_) return;
  started_ = false;
  controls_.stop();
  context_.sensors().stop();
}

}  // namespace my_app
