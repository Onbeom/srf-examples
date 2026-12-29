#pragma once
// configs/arms.yaml: 두 팔의 모양 (URDF · SRDF) · 제어기와 그 관절 · 손끝 · 한계 · CAN. robot · simulator · viz_web · move 가 모두 이것으로 읽는다
#include <map>
#include <string>
#include <vector>

#include "openarm_srf/openarm_base_hardware.hpp"
#include "srf_engine/app_config.hpp"
#include "srf_engine/util/json.hpp"

namespace openarm {

class ArmsConfig {
 public:
  struct Controller {
    std::vector<std::string> joints;
    std::string tip;  // 손끝의 링크. 비면 그리퍼다
  };
  struct Can {
    std::string right, left;
    bool fd = false;
  };

  ArmsConfig() = default;  // 팔이 없다: 설정 없이 켠 화면
  explicit ArmsConfig(const srf_engine::Json& arms, std::map<std::string, std::string> packages = {});  // 제어기가 하나도 없으면 std::runtime_error
  static ArmsConfig load(const srf_engine::AppConfig& app);                                             // app.yaml 의 configs 의 arms. 없으면 std::runtime_error

  [[nodiscard]] const std::map<std::string, Controller>& controllers() const { return controllers_; }
  [[nodiscard]] const Controller& controller(const std::string& name) const;  // 없으면 std::runtime_error
  [[nodiscard]] const std::string& root_frame() const { return root_frame_; }
  [[nodiscard]] double max_speed() const { return max_speed_; }  // rad/s
  [[nodiscard]] const Can& can() const { return can_; }
  [[nodiscard]] bool simulator_only() const { return simulator_only_; }  // 진짜 팔에는 너무 빠른 한계다
  [[nodiscard]] const std::map<std::string, std::string>& packages() const { return packages_; }

  // 부를 때 파일을 읽는다. 못 읽으면 std::runtime_error: 화면은 로봇의 파일이 없어도 켜진다
  [[nodiscard]] std::string urdf() const { return text("urdf", urdf_); }
  [[nodiscard]] std::string srdf() const { return text("srdf", srdf_); }
  [[nodiscard]] std::vector<openarm_srf::Joint> joints() const { return openarm_srf::openarm_joints(urdf(), max_speed_, max_finger_speed_); }  // 모터가 있는 관절 전부, 이 설정의 빠르기로

 private:
  [[nodiscard]] std::string text(const char* key, const std::string& uri) const;

  std::map<std::string, std::string> packages_;
  std::map<std::string, Controller> controllers_;
  std::string urdf_, srdf_, root_frame_;
  double max_speed_ = 0.0, max_finger_speed_ = 0.0;  // rad/s, m/s
  Can can_;
  bool simulator_only_ = false;
};

}  // namespace openarm
