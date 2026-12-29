#include "viz/core/joint_limits.hpp"

#include <exception>

#include "srf_engine/urdf.hpp"

namespace openarm {

std::map<std::string, JointLimits> JointLimits::of(const std::string& urdf) {
  std::map<std::string, JointLimits> out;
  if (urdf.empty()) return out;
  try {
    for (const auto& joint : srf_engine::parse_urdf(urdf).joints)
      if (joint.has_limits) out[joint.name] = {.linear = joint.type == "prismatic", .lower = joint.lower, .upper = joint.upper, .effort = joint.effort};
  } catch (const std::exception&) {  // 한계를 모르면 막대도 움직이기도 없다
  }
  return out;
}

}  // namespace openarm
