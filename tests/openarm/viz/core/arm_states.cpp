#include "viz/core/arm_states.hpp"

#include <utility>

#include "srf_engine/msgs.hpp"
#include "srf_engine/net/message_origin.hpp"

namespace openarm {

using namespace srf_engine::msgs;

ArmStates::ArmStates(srf_engine::Node& node) {
  node.subscribe<JointState>("joint_states", [this](const JointState& state) {
    srf_manipulation::Pose at;
    for (std::size_t i = 0; i < state.name.size() && i < state.position.size(); ++i) at[state.name[i]] = state.position[i];
    std::lock_guard<std::mutex> lock(mutex_);
    auto& own = states_[srf_engine::net::message_origin().name];
    own.at = std::move(at);
    own.count = ++count_;
  });
  node.subscribe<String>("robot_description", [this](const String& urdf) {
    auto limits = JointLimits::of(urdf.data);
    std::lock_guard<std::mutex> lock(mutex_);
    states_[srf_engine::net::message_origin().name].limits = std::move(limits);
  }, srf_engine::QOS_LATCHED);
}

ArmStates::State ArmStates::of(const srf_engine::net::AppFilter& app) const {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!app.any()) {
    const auto found = states_.find(app.entries().front().name);
    return found == states_.end() ? State{} : found->second;
  }
  State newest;
  for (const auto& [name, state] : states_) if (state.count > newest.count) newest = state;
  return newest;
}

}  // namespace openarm
