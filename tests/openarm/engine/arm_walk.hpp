#pragma once
// 두 팔이 한 걸음씩 이어 가는 길 하나를 내내 지켜본다 (ArmCheck::walk). 걸음마다 새로 보면 안 된다: 이미 가까운 부분은 처음보다 4 mm 까지 봐 주므로, 봐 주는 것이 걸음마다 쌓여 닿을 때까지 들어간다
#include <optional>
#include <string>
#include <vector>

#include "srf_manipulation/self_collision.hpp"

namespace openarm {

class ArmWalk {
 public:
  ArmWalk(const srf_manipulation::SelfCollision& body, srf_manipulation::Pose now, double nearer = srf_manipulation::SelfCollision::Watch::kCell);  // body 가 이것보다 오래 산다. nearer: 이미 가까운 쌍이 더 다가가도 되는 만큼

  // names 의 관절이 곧게 positions 까지, 나머지는 앞의 걸음이 보낸 자리에 서 있다. 빈 글, 또는 까닭: 그러면 앞의 자리에 그대로다
  [[nodiscard]] std::string step(const std::vector<std::string>& names, const std::vector<double>& positions);

  // 팔이 앞의 걸음을 거절했다: names 의 관절은 positions 에 있다. 여기서 다시 시작한다. 가까웠던 것은 여기서보다 다가가지만 않으면 되므로, 처진 팔도 빠져나온다
  void restart(const std::vector<std::string>& names, const std::vector<double>& positions);

  // 그 자리에 있으면 무엇에 너무 가까운가. 가는 길은 안 본다. 빈 글: 괜찮다
  [[nodiscard]] std::string at(const std::vector<std::string>& names, const std::vector<double>& positions) const;

  // names 의 관절이 곧 가 있을 자리를 적어 둔다. meets(): 다른 팔이 저마다 적어 둔 자리에 있을 때 at() 과 같은 것을 본다. 두 팔이 함께 다가가면 at_ 만 봐서는 늦다
  void coming(const std::vector<std::string>& names, const std::vector<double>& positions);
  [[nodiscard]] std::string meets(const std::vector<std::string>& names, const std::vector<double>& positions) const;

 private:
  const srf_manipulation::SelfCollision* body_;
  double nearer_;
  [[nodiscard]] srf_manipulation::Pose with(const std::vector<std::string>& names, const std::vector<double>& positions) const;

  srf_manipulation::Pose at_, coming_;
  std::optional<srf_manipulation::SelfCollision::Watch> watch_;
};

}  // namespace openarm
