#pragma once
// 두 팔이 서로, 또는 제 몸에 닿나: URDF 의 collision 메시와 SRDF (늘 붙어 있어 안 봐도 되는 쌍) 로. 사람 · 책상 · 쥔 물체는 모른다
//   path(): 보내기 전에 갈 길을 끝까지. guard(): 움직이는 내내 — 두 팔이 함께 가거나, 팔이 시킨 길에서 벗어날 때를 막는다
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "engine/arm_walk.hpp"
#include "openarm_srf/openarm_base_hardware.hpp"
#include "srf_engine/util/json.hpp"
#include "srf_manipulation/self_collision.hpp"

namespace openarm {

inline constexpr double kCycle = 0.01;  // s: 제어 루프의 주기. engine/robot 이 이 빠르기로 돌고 guard() 가 이것으로 빠르기를 안다

class ArmCheck {
 public:
  // arms: configs/arms.yaml 의 urdf · srdf. 파일이나 메시가 하나라도 없으면 std::runtime_error
  ArmCheck(const srf_engine::Json& arms, const std::map<std::string, std::string>& packages);

  // names 의 관절이 now 에서 points 를 차례로 곧게 지나갈 때, 나머지 관절은 now 에 서 있다. 빈 글, 또는 까닭 (영어)
  [[nodiscard]] std::string path(const std::vector<std::string>& names, const std::vector<std::vector<double>>& points, const srf_manipulation::Pose& now) const;

  // now 에서 goal 까지 닿지 않고 가는 길: 곧게, 안 되면 팔을 옆으로 벌리고 돌아서. path() 가 받는 점들 (마지막이 goal). 비면 못 찾았다
  [[nodiscard]] std::vector<std::vector<double>> around(const std::vector<std::string>& names, const std::vector<double>& goal, const srf_manipulation::Pose& now) const;

  // now 에서 시작해 한 걸음씩 이어 갈 길. 없으면 error 가 까닭. 이것보다 오래 살아야 한다
  [[nodiscard]] std::optional<ArmWalk> walk(const srf_manipulation::Pose& now, std::string& error, double nearer = srf_manipulation::SelfCollision::Watch::kCell) const;

  // OpenArmBaseHardware::set_guard 에 넘긴다. 이것보다 오래 살아야 한다
  [[nodiscard]] openarm_srf::OpenArmBaseHardware::Guard guard(std::vector<openarm_srf::Joint> joints) const;

 private:
  std::vector<std::string> joints_;                                  // 모터가 있는 관절 전부
  std::unique_ptr<const srf_manipulation::SelfCollision> far_, near_;  // 길을 볼 때의 틈, 움직이는 내내의 틈
};

[[nodiscard]] std::string text_of(const srf_engine::Json& arms, const char* key, const std::map<std::string, std::string>& packages);  // arms 의 key 가 가리키는 파일의 글

}  // namespace openarm
