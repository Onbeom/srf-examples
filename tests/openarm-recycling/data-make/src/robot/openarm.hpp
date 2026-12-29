#pragma once
// 벨트 옆에 선 OpenArm 하나: 두 팔의 자세를 고르고, 그 자세의 몸 · 카메라 자리를 준다. 메시와 URDF 는 저장소에 없다 (README)
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "dice.hpp"
#include "scene/thing.hpp"
#include "srf_engine/urdf.hpp"
#include "srf_simulator/render/scene_renderer.hpp"

namespace openarm_recycling::data_make {

class OpenArm {
 public:
  using Joints = std::map<std::string, double>;
  using Poses = std::map<std::string, srf_simulator::render::Pose>;

  OpenArm(const std::string& urdf, const std::map<std::string, std::string>& packages, const srf_engine::Json& config);

  // 두 팔의 자세: 벨트 위에서 일하거나 물러나 있다. looking = 그 팔의 손목 카메라가 벨트 (되도록 물건) 를 본다. 못 찾으면 비어 있다
  [[nodiscard]] std::optional<Joints> pose(const srf_simulator::render::Pose& base, const std::vector<Thing>& things, const std::string& looking, Dice& dice) const;
  [[nodiscard]] srf_simulator::render::Pose link(const srf_simulator::render::Pose& base, const Joints& joints, const std::string& name) const;
  void add_instances(const srf_simulator::render::Pose& base, const Joints& joints, std::vector<srf_simulator::render::Instance>& out, Dice& dice) const;  // 몸의 색은 dice 로

 private:
  [[nodiscard]] bool clear(const Poses& poses, const std::string& side, const std::vector<Thing>& things) const;    // 벨트 · 물건을 뚫지 않는다
  [[nodiscard]] bool working(const Poses& poses, const std::string& side, double x) const;
  [[nodiscard]] bool resting(const Poses& poses, const std::string& side) const;
  [[nodiscard]] bool looks(const Poses& poses, const std::string& side, double x, const std::vector<Thing>& things, bool at_item) const;

  srf_engine::Json config_;
  srf_engine::UrdfRobot robot_;
  srf_simulator::render::RobotMesh mesh_;
};

}  // namespace openarm_recycling::data_make
