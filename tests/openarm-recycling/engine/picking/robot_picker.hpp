#pragma once
// 로봇 한 대의 줍기: 통마다 그 통 쪽의 팔이 그 종류를 맡는다 (왼쪽 · 오른쪽은 통이 놓인 자리에서 나온다)
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "engine/arm_check.hpp"
#include "engine/picking/arm_picker.hpp"
#include "engine/planning/arm_model.hpp"

namespace openarm_recycling {

class RobotPicker {
 public:
  // bins: 이 로봇의 통들, map: 둘레의 안 움직이는 것, now: 지금 자세, gains: 관절 → 모터의 게인 (N·m/rad). context · check · source 가 이것보다 오래 산다
  RobotPicker(srf_engine::Context& context, const srf_engine::Json& arms, const std::map<std::string, std::string>& packages, const openarm::ArmCheck& check, const srf_engine::msgs::Transform& world_from_robot,
              const srf_manipulation::PlanningScene::Map& map, const srf_manipulation::Pose& now, const Belt& belt, const std::vector<Bin>& bins, const ItemSource& source, const std::map<std::string, double>& gains);
  void start();
  void stop();
  [[nodiscard]] const ArmPicker& arm(std::size_t i) const { return sides_.at(i)->picker; }
  [[nodiscard]] std::size_t arms() const { return sides_.size(); }

 private:
  struct Side {  // 팔 하나에 딸린 것. 차례가 곧 만드는 차례다
    ArmModel model;
    srf_manipulation::PlanningScene scene;
    PickPlanner planner;
    ArmClient client;
    ArmPicker picker;
    Side(srf_engine::Context& context, const srf_engine::Json& arms, const std::string& side, const std::map<std::string, std::string>& packages, const openarm::ArmCheck& check, const srf_engine::msgs::Transform& world_from_robot,
         const srf_manipulation::PlanningScene::Map& map, const srf_manipulation::Pose& now, const Belt& belt, const Bin& bin, const ItemSource& source, const std::map<std::string, double>& gains);
  };
  std::vector<std::unique_ptr<Side>> sides_;
};

}  // namespace openarm_recycling
