#include "engine/robot.hpp"

#include <stdexcept>
#include <utility>

#include "engine/arm_controller.hpp"
#include "openarm_srf/nodes/openarm_node.hpp"
#include "opencr_srf/nodes/e_stop_node.hpp"
#include "srf_control/controllers/joint_state_broadcaster.hpp"
#include "srf_control/nodes/controller_manager_node.hpp"
#include "srf_engine/device/device_manager.hpp"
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

Robot::Robot(srf_engine::Context& context, openarm_srf::OpenArmBaseHardware& device, const ArmCheck& check, const RobotOptions& options) : context_(context) {
  using Params = std::map<std::string, srf_engine::ParamValue>;
  using Strings = std::vector<std::string>;
  if (!options.controllers.empty()) device.set_guard(check.guard(device.joints()));  // 장치가 돌기 전에
  auto arms = std::make_unique<openarm_srf::OpenArmNode>(context, device, "openarm", Params{{"autostart_node", options.activate}});
  using State = srf_engine::msgs::lifecycle_msgs::State;
  if (!options.activate && !arms->configure()) throw std::runtime_error("the arms cannot be read: " + arms->state_reason());
  if (options.activate && arms->get_current_state().id != State::PRIMARY_STATE_ACTIVE) throw std::runtime_error("the arms got no torque: " + arms->state_reason());
  Strings joints, plugins{"joint_state_broadcaster"};
  for (const auto& joint : device.joints()) joints.push_back(joint.name);
  Params parameters{{"update_rate", 1.0 / kCycle}, {"joint_state_broadcaster.type", std::string("joint_state_broadcaster/JointStateBroadcaster")}, {"joint_state_broadcaster.joints", joints}};
  for (const auto& [name, of] : options.controllers) {
    plugins.push_back(name);
    parameters[name + ".type"] = std::string("joint_trajectory_controller/JointTrajectoryController");
    parameters[name + ".joints"] = of;
  }
  parameters["controller_plugins"] = plugins;
  srf_control::ControllerRegistry types;  // 이 둘뿐: 검사 없이 모터에 쓰는 제어기는 이름으로도 못 부른다
  types.add("joint_state_broadcaster/JointStateBroadcaster", [] { return std::make_unique<srf_control::JointStateBroadcaster>(); });
  types.add("joint_trajectory_controller/JointTrajectoryController", [&device, &check] { return std::make_unique<ArmController>(device, check); });
  auto manager = std::make_unique<srf_control::ControllerManagerNode>(context, "controller_manager", std::move(parameters), arms->control(), std::move(types));
  context.devices().set_control_hook([manager = manager.get()](double time, double period) { manager->update(time, period); }, kCycle);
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
  context_.devices().stop();
  while (!nodes_.empty()) nodes_.pop_back();  // 만든 차례의 반대로
}

void Robot::start() {
  if (!context_.devices().start()) throw std::runtime_error("the control loop did not start");
}

}  // namespace openarm
