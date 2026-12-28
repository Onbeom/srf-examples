#include "engine/robot.hpp"

#include <stdexcept>
#include <utility>

#include "openarm_srf/nodes/openarm_node.hpp"
#include "opencr_srf/nodes/e_stop_node.hpp"
#include "srf_control/nodes/controller_manager_node.hpp"
#include "srf_tf/nodes/robot_state_publisher_node.hpp"
#include "srf_tf/tf_topics.hpp"

namespace openarm {

RobotOptions robot_options(const srf_engine::Json& arms, std::string robot_description) {
  RobotOptions options;
  options.robot_description = std::move(robot_description), options.root_frame = arms["root_frame"].as_string();
  for (const auto& [name, joints] : arms["controllers"].as_object())
    for (const auto& joint : joints.as_array()) options.controllers[name].push_back(joint.as_string());
  if (options.controllers.empty()) throw std::runtime_error("arms config: controllers is empty");
  return options;
}

Robot::Robot(srf_engine::Context& context, openarm_srf::OpenArmDevice& device, const RobotOptions& options) : controls_(context) {
  using Params = std::map<std::string, srf_engine::ParamValue>;
  using Strings = std::vector<std::string>;
  auto arms = std::make_unique<openarm_srf::OpenArmNode>(context, controls_, device);
  Strings joints, plugins{"joint_state_broadcaster"};
  for (const auto& joint : device.joints()) joints.push_back(joint.name);
  Params parameters{{"update_rate", 100.0}, {"joint_state_broadcaster.type", std::string("joint_state_broadcaster/JointStateBroadcaster")}, {"joint_state_broadcaster.joints", joints}};
  for (const auto& [name, of] : options.controllers) {
    plugins.push_back(name);
    parameters[name + ".type"] = std::string("joint_trajectory_controller/JointTrajectoryController");
    parameters[name + ".joints"] = of;
  }
  parameters["controller_plugins"] = plugins;
  auto manager = std::make_unique<srf_control::ControllerManagerNode>(context, "controller_manager", std::move(parameters), arms->control());
  controls_.set_control_hook([manager = manager.get()](double time, double period) { manager->update(time, period); }, 0.01);
  nodes_.push_back(std::move(manager));
  nodes_.push_back(std::move(arms));
  nodes_.push_back(std::make_unique<opencr_srf::EStopNode>(context, device));
  nodes_.push_back(std::make_unique<srf_tf::RobotStatePublisherNode>(context, "robot_state_publisher", Params{{"robot_description", options.robot_description}}));
  if (options.root_frame.empty()) return;
  auto fixed = std::make_unique<srf_engine::Node>(context, "fixed_base");
  srf_engine::msgs::TransformStamped frame;
  frame.header.frame_id = "map", frame.child_frame_id = options.root_frame;
  srf_tf::StaticTransformBroadcaster(*fixed).send_transform(frame);
  nodes_.push_back(std::move(fixed));
}

Robot::~Robot() {
  controls_.stop();
  while (!nodes_.empty()) nodes_.pop_back();  // 만든 차례의 반대로
}

void Robot::start() {
  if (!controls_.start()) throw std::runtime_error("the control loop did not start");
}

}  // namespace openarm
