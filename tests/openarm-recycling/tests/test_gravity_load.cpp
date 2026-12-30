// 무게가 관절에 거는 힘: 옆으로 뻗은 팔은 질량 × 팔의 길이, 늘어뜨린 팔은 0. 사슬 밖의 손가락도 센다
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "engine/planning/gravity_load.hpp"

using namespace openarm_recycling;

namespace {
void check(bool ok, const char* what) {
  if (!ok) std::fprintf(stderr, "failed: %s\n", what), std::exit(1);
}
}  // namespace

int main() {
  // 어깨 (z 1 m) 에서 +x 로 0.4 m 팔, 그 끝의 팔꿈치에서 0.2 m, 끝에 손가락. 축은 둘 다 +y: 돌면 아래로 간다
  const auto robot = srf_engine::parse_urdf(R"(
<robot name="arm">
  <link name="base"><inertial><mass value="50"/></inertial></link>
  <link name="upper"><inertial><origin xyz="0.2 0 0"/><mass value="2"/></inertial></link>
  <link name="lower"><inertial><origin xyz="0.1 0 0"/><mass value="1"/></inertial></link>
  <link name="tip"/>
  <link name="finger"><inertial><origin xyz="0.05 0 0"/><mass value="0.5"/></inertial></link>
  <joint name="shoulder" type="revolute"><parent link="base"/><child link="upper"/><origin xyz="0 0 1"/><axis xyz="0 1 0"/><limit lower="-3" upper="3" effort="1" velocity="1"/></joint>
  <joint name="elbow" type="revolute"><parent link="upper"/><child link="lower"/><origin xyz="0.4 0 0"/><axis xyz="0 1 0"/><limit lower="-3" upper="3" effort="1" velocity="1"/></joint>
  <joint name="end" type="fixed"><parent link="lower"/><child link="tip"/><origin xyz="0.2 0 0"/></joint>
  <joint name="slide" type="prismatic"><parent link="lower"/><child link="finger"/><origin xyz="0.2 0 0"/><axis xyz="0 1 0"/><limit lower="0" upper="0.04" effort="1" velocity="1"/></joint>
</robot>)");
  std::string error;
  const auto chain = srf_manipulation::ArmChain::from_urdf(robot, "base", "tip", {"shoulder", "elbow"}, error);
  check(chain.has_value(), error.c_str());
  const GravityLoad load(robot, *chain);
  const double g = 9.81, elbow = g * (1 * 0.1 + 0.5 * 0.25), shoulder = g * (2 * 0.2 + 1 * 0.5 + 0.5 * 0.65);
  const auto near = [](double a, double b) { return std::abs(a - b) < 1e-6; };
  const auto stretched = load.torques(*chain, {0.0, 0.0}), hanging = load.torques(*chain, {srf_manipulation::Joints::value_type(std::acos(0.0)), 0.0}), folded = load.torques(*chain, {0.0, std::acos(0.0)});
  check(near(stretched[0], shoulder) && near(stretched[1], elbow), "a stretched arm: mass times distance, downwards is +");
  check(near(hanging[0], 0.0) && near(hanging[1], 0.0), "a hanging arm has no load");
  check(near(folded[1], 0.0) && near(folded[0], g * (2 * 0.2 + 1.5 * 0.4)), "the forearm hangs under the elbow");
  std::puts("ok");
}
