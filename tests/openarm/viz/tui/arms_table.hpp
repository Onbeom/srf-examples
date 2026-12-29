#pragma once
// 두 팔의 관절 표 (터미널 가운데 보기): 이름 · 값 · 막대 (● 지금, ◆ 가는 곳) · 힘 · 토크. 넓으면 두 팔을 나란히, 좁으면 위아래로.
//   ↑↓ 관절 · o 다른 팔의 같은 관절 · ←→ 1° (1 mm) 씩 · Shift ←→ 5 씩 · Enter 값 적기. 그 밖의 키는 화면 (ArmsPage) 의 메뉴가 받는다
#include <functional>
#include <string>
#include <vector>

#include <ftxui/dom/elements.hpp>

#include "srf_viz/tui/component.hpp"
#include "viz/core/arms_model.hpp"

namespace openarm::tui {

class ArmsTable final : public srf_viz::tui::Component {
 public:
  ArmsTable(ArmsModel& model, std::function<void(const ArmsModel::Joint&)> type) : model_(model), type_(std::move(type)) {}

  [[nodiscard]] bool focusable() const override { return true; }
  [[nodiscard]] std::string hints() const override;
  bool on_key(const srf_viz::core::Key& key) override;
  [[nodiscard]] ftxui::Element render(const srf_viz::tui::RenderContext& context) override;

  [[nodiscard]] const ArmsModel::Joint* chosen() const;  // 관절이 아직 없으면 nullptr

 private:
  void nudge(const ArmsModel::Joint& joint, double by);  // by: 화면의 값 (° · mm)
  [[nodiscard]] ftxui::Element row(const ArmsModel::Joint& joint, int width, bool chosen) const;

  ArmsModel& model_;
  std::function<void(const ArmsModel::Joint&)> type_;
  std::size_t at_ = 0;
};

}  // namespace openarm::tui
