#include "engine/engine.hpp"

#include <stdexcept>

#include "srf_tf/tf_topics.hpp"

namespace openarm {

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
  return options;
}

Engine::Engine(srf_engine::Context& context, const EngineOptions& options) : node_(context, "openarm"), bridge_(options.bridge) {
  if (!options.root_frame.empty()) {
    srf_engine::msgs::TransformStamped fixed;
    fixed.header.frame_id = "map";
    fixed.child_frame_id = options.root_frame;
    srf_tf::StaticTransformBroadcaster(node_).send_transform(fixed);
  }
  bridge_.start(context);
}

Engine::~Engine() { bridge_.shutdown(); }

}  // namespace openarm
