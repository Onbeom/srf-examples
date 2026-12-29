#include "engine/planning/gravity_load.hpp"

#include <algorithm>

#include "srf_engine/math.hpp"

namespace openarm_recycling {

namespace math = srf_engine::math;
using srf_engine::msgs::Transform;
using srf_engine::msgs::Vector3;
using srf_manipulation::ArmChain;
using srf_manipulation::Joints;

GravityLoad::GravityLoad(const srf_engine::UrdfRobot& robot, const ArmChain& chain) : lumps_(chain.segments.size()) {
  for (const auto& link : robot.links) {
    if (link.mass <= 0.0) continue;
    // 사슬의 link 가 나올 때까지 거슬러 오른다. 사슬 밖의 관절 (손가락) 은 0 에 있다고 본다
    Vector3 center{link.center_of_mass[0], link.center_of_mass[1], link.center_of_mass[2]};
    for (std::string name = link.name; name != robot.root;) {
      const auto at = std::find_if(chain.segments.begin(), chain.segments.end(), [&](const auto& segment) { return segment.child_link == name; });
      if (at != chain.segments.end()) {
        auto& lump = lumps_[static_cast<std::size_t>(at - chain.segments.begin())];
        const double sum = lump.mass + link.mass, a = lump.mass / sum, b = link.mass / sum;
        lump = {sum, {lump.center.x * a + center.x * b, lump.center.y * a + center.y * b, lump.center.z * a + center.z * b}};
        break;
      }
      const auto joint = std::find_if(robot.joints.begin(), robot.joints.end(), [&](const auto& one) { return one.child == name; });
      center = math::apply(Transform{{joint->xyz[0], joint->xyz[1], joint->xyz[2]}, math::from_rpy(joint->rpy[0], joint->rpy[1], joint->rpy[2])}, center);
      name = joint->parent;
    }
  }
}

Joints GravityLoad::torques(const ArmChain& chain, const Joints& q) const {
  constexpr double kGravity = 9.81;
  const auto links = chain.link_transforms(q);
  Joints out(chain.joint_names.size(), 0.0);
  double mass = 0.0;
  Vector3 moment{};  // 이 관절부터 손끝까지의 질량 · 자리
  for (std::size_t k = links.size(); k-- > 0;) {
    const auto center = math::apply(links[k].second, lumps_[k].center);
    mass += lumps_[k].mass, moment.x += lumps_[k].mass * center.x, moment.y += lumps_[k].mass * center.y;
    const auto& segment = chain.segments[k];
    if (!segment.movable || segment.prismatic) continue;
    const auto axis = math::rotate(links[k].second.rotation, segment.axis);
    const auto& at = links[k].second.translation;
    out[static_cast<std::size_t>(segment.joint_index)] = kGravity * (axis.y * (moment.x - mass * at.x) - axis.x * (moment.y - mass * at.y));  // 축 · (팔 × 무게)
  }
  return out;
}

}  // namespace openarm_recycling
