#pragma once
// 월드의 통 하나: 담을 종류들과 맡은 팔. 설정 한 곳 (configs/line.yaml 의 bins) 에서 로봇마다 한 벌씩 나온다
#include <array>
#include <string>
#include <vector>

#include "srf_engine/util/json.hpp"

namespace openarm_recycling {

struct LineBin {
  std::string name;                 // 월드에서의 이름: 로봇의 것은 뒤에 _1, _2 …
  std::string robot, arm;           // 비면 아무도 맡지 않는다: 남은 것이 벨트 끝에서 떨어진다
  std::vector<std::string> kinds;
  double top = 0.0;                 // m
  std::array<double, 2> inside{};   // m: 안쪽의 크기 (통의 x, y)
  std::vector<std::string> limp;    // 그 가운데 무른 종류

  [[nodiscard]] bool takes(const std::string& kind) const;
  [[nodiscard]] static std::vector<LineBin> all(const srf_engine::Json& line, const std::vector<std::string>& robots);  // robots: 월드에 적힌 차례. 두 통이 같은 종류를 말하면 던진다
};

}  // namespace openarm_recycling
