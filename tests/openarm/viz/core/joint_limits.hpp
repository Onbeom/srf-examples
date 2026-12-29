#pragma once
// robot_description 이 관절에 대해 말하는 것 (웹의 front/limits.ts)
#include <map>
#include <string>

namespace openarm {

// rad · N·m, 손가락은 m · N
struct JointLimits {
  bool linear = false;
  double lower = 0.0, upper = 0.0;
  double effort = 0.0;  // 모터가 낼 수 있는 가장 큰 힘. 0 = 안 적혀 있다

  [[nodiscard]] double near() const { return linear ? 0.0005 : 0.005; }        // 이만큼 가까우면 다 왔다
  [[nodiscard]] double scale() const { return linear ? 1000.0 : 57.29577951308232; }  // 화면의 값: mm · °
  [[nodiscard]] const char* unit() const { return linear ? "mm" : "°"; }
  [[nodiscard]] const char* effort_unit() const { return linear ? "N" : "N·m"; }

  [[nodiscard]] static std::map<std::string, JointLimits> of(const std::string& urdf);  // 못 읽으면 비어 있다
};

}  // namespace openarm
