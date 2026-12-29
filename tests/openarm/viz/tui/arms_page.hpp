#pragma once
// OpenArm 화면 (터미널): 가운데 = 관절 표 (ArmsTable), 오른쪽 칸 = 팔 움직이기 · 멈추기 · 기본자세 · 토크. 화면을 떠나면 팔이 선다
#include <functional>
#include <optional>
#include <string>

#include "srf_viz/tui/pages/page.hpp"
#include "viz/core/arms_model.hpp"
#include "viz/tui/arms_table.hpp"

namespace srf_viz::tui {
class App;
}

namespace openarm::tui {

class ArmsPage final : public srf_viz::tui::Page {
 public:
  ArmsPage(srf_viz::tui::App& app, ArmsModel& model, std::function<void()> read);  // read: 0.1 초마다, 받은 것을 model 에 넣고 tick
  [[nodiscard]] srf_viz::tui::Component* main_view() override { return &table_; }
  [[nodiscard]] bool focus_main_on_enter() const override { return true; }
  void on_leave() override;
  void tick() override { read_(); }

 private:
  void home();  // 팔 움직이기가 꺼져 있으면 먼저 묻는다
  void type(const ArmsModel::Joint& joint);
  void torque(std::optional<bool> now, const std::string& joint);  // 푸는 것은 한 번 더 묻는다: 떨어진다

  srf_viz::tui::App& app_;
  ArmsModel& model_;
  std::function<void()> read_;
  ArmsTable table_;
};

}  // namespace openarm::tui
