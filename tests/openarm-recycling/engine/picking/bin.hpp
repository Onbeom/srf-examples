#pragma once
// 팔이 물건을 놓는 통 하나
#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace openarm_recycling {

struct Bin {
  std::string name;
  std::vector<std::string> kinds;  // 담을 종류
  double x = 0.0, y = 0.0, top = 0.0;
  std::array<double, 2> inside{};  // m: 안쪽의 크기 (x, y)
  std::vector<std::string> limp;   // 그 가운데 무른 종류: 손보다 넓어도 위에서 누르며 닫으면 모인다

  [[nodiscard]] bool gathers(const std::string& kind) const { return std::find(limp.begin(), limp.end(), kind) != limp.end(); }
  [[nodiscard]] bool takes(const std::string& kind) const { return std::find(kinds.begin(), kinds.end(), kind) != kinds.end(); }
};

}  // namespace openarm_recycling
