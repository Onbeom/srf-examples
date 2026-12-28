#include "engine/engine.hpp"

#include <any>
#include <chrono>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "srf_engine/net/origin.hpp"
#include "srf_tf/tf_topics.hpp"

namespace openarm {
namespace {
constexpr double kSilent = 1.0;  // 초: joint_states 가 이만큼 안 오면 ROS 가 끊긴 것으로 본다
double steady() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
}  // namespace

EngineOptions engine_options(const srf_engine::Json& ros2) {
  if (!ros2["domain_id"].is_number()) throw std::runtime_error("ros2 config: domain_id is missing");
  using ros2_bridge_srf::Direction;
  using ros2_bridge_srf::Reliability;
  EngineOptions options;
  options.root_frame = ros2["root_frame"].as_string();
  auto& bridge = options.bridge;
  bridge.node_name = "srf_openarm_bridge";
  bridge.domain_id = static_cast<std::size_t>(ros2["domain_id"].as_int());
  bridge.discovery_range = ros2["discovery_range"].as_string("LOCALHOST");
  bridge.topics = {
      {"joint_states", "sensor_msgs/JointState", Direction::RosToSrf, srf_engine::QOS_DEFAULT, Reliability::Reliable, {}},
      {"tf", "tf2_msgs/TFMessage", Direction::RosToSrf, srf_engine::QOS_TF, Reliability::Reliable, {}},
      {"tf_static", "tf2_msgs/TFMessage", Direction::RosToSrf, srf_engine::QOS_TF_STATIC, Reliability::Reliable, {}},
      {"robot_description", "std_msgs/String", Direction::RosToSrf, srf_engine::QOS_LATCHED, Reliability::Reliable, {}},
  };
  if (ros2["commands"].as_bool()) {
    options.limits.max_rad_per_s = ros2["limits"]["rad_per_s"].as_double();
    options.limits.max_m_per_s = ros2["limits"]["m_per_s"].as_double();
    for (const double limit : {options.limits.max_rad_per_s, options.limits.max_m_per_s}) {
      if (!std::isfinite(limit) || limit <= 0.0) throw std::runtime_error("ros2 config: limits.rad_per_s and limits.m_per_s must be above 0");
    }
    for (const auto& [name, joints] : ros2["controllers"].as_object()) {
      for (const auto& joint : joints.as_array()) options.controllers[name].push_back(joint.as_string());
    }
    if (options.controllers.empty()) throw std::runtime_error("ros2 config: commands is true but controllers is empty");
  }
  return options;
}

ros2_bridge_srf::Ros2BridgeOptions Engine::with_commands(const EngineOptions& options) {
  auto bridge = options.bridge;
  for (const auto& [controller, joints] : options.controllers) {
    ros2_bridge_srf::ActionRoute route;
    route.name = controller + "/follow_joint_trajectory";
    route.type = "control_msgs/FollowJointTrajectory";
    route.direction = ros2_bridge_srf::Direction::SrfToRos;
    route.check = [this, joints = joints](const std::any& goal) { return guard_.check(std::any_cast<const srf_engine::msgs::control::FollowJointTrajectoryGoal&>(goal), joints, steady()); };
    route.cancel_when_gone = true;  // 세울 사람이 사라지면 팔을 세운다
    bridge.actions.push_back(std::move(route));
  }
  return bridge;
}

Engine::Engine(srf_engine::Context& context, const EngineOptions& options) : guard_(options.limits), node_(context, "openarm"), bridge_(with_commands(options)) {
  if (!options.controllers.empty()) {
    // 문지기는 ROS 에서 온 것만 믿는다: 다른 App 이 같은 토픽을 내도 듣지 않는다
    node_.subscribe<srf_engine::msgs::String>("robot_description", [this](const srf_engine::msgs::String& urdf) {
      if (!srf_engine::net::message_origin().remote()) guard_.set_description(urdf.data);
    }, srf_engine::QOS_LATCHED);
  }
  node_.subscribe<srf_engine::msgs::JointState>("joint_states", [this](const srf_engine::msgs::JointState& state) {
    if (srf_engine::net::message_origin().remote()) return;
    joints_at_ = steady();
    guard_.set_joints(state, joints_at_);
  });
  node_.create_wall_timer(1.0, [this] { report_ros2(); });
  if (!options.root_frame.empty()) {
    srf_engine::msgs::TransformStamped fixed;
    fixed.header.frame_id = "map";
    fixed.child_frame_id = options.root_frame;
    srf_tf::StaticTransformBroadcaster(node_).send_transform(fixed);
  }
  bridge_.start(context);
}

void Engine::report_ros2() {
  srf_engine::msgs::DiagnosticStatus status;
  status.name = "ros2";
  const double silent = steady() - joints_at_;
  if (joints_at_ == 0.0) {
    status.level = 2;
    status.message = "not connected: no joint_states from ROS 2 yet";
  } else if (silent > kSilent) {
    status.level = 2;
    status.message = "disconnected: no joint_states from ROS 2 for " + std::to_string(static_cast<long>(silent)) + " s";
  } else {
    status.message = "connected";
  }
  srf_engine::msgs::DiagnosticArray array;
  array.header.stamp = node_.now();
  array.status.push_back(std::move(status));
  node_.publish(srf_engine::DIAGNOSTICS_TOPIC_NAME, std::move(array), srf_engine::QOS_DIAGNOSTICS);
}

Engine::~Engine() { bridge_.shutdown(); }

}  // namespace openarm
