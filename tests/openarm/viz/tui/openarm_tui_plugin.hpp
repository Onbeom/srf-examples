#pragma once
// 터미널 화면의 OpenArm 탭 (ArmsPage). 켜면 바로 이 화면이다. App 은 executor_threads > 0 이고 ArmTeleop::remappings 를 가져야 한다
#include <memory>

#include "srf_viz/core/connection.hpp"
#include "srf_viz/core/models/diagnostics/device_status.hpp"
#include "srf_viz/tui/plugin.hpp"
#include "viz/core/arms_model.hpp"

namespace openarm::tui {

class OpenArmTuiPlugin final : public srf_viz::tui::Plugin {
 public:
  OpenArmTuiPlugin(const ArmsConfig& arms, const ArmCheck* check) : arms_(arms), check_(check) {}  // 둘 다 이것보다 오래 산다
  [[nodiscard]] srf_viz::tui::PluginInfo info() const override { return {"openarm", "OpenArm"}; }
  void install(srf_viz::tui::App& app) override;

 private:
  const ArmsConfig& arms_;
  const ArmCheck* check_;
  std::unique_ptr<srf_viz::core::DeviceStatus> status_;
  std::unique_ptr<ArmsModel> model_;
  srf_viz::core::Connection told_;
};

}  // namespace openarm::tui
