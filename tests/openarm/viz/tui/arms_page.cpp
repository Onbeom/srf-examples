#include "viz/tui/arms_page.hpp"

#include <cstdio>
#include <optional>
#include <string>
#include <utility>

#include "srf_viz/core/i18n.hpp"
#include "srf_viz/core/ui_spec.hpp"
#include "srf_viz/tui/app.hpp"
#include "srf_viz/tui/menus/action_item.hpp"
#include "srf_viz/tui/menus/toggle_item.hpp"

namespace openarm::tui {

using srf_viz::i18n::tr_later;

ArmsPage::ArmsPage(srf_viz::tui::App& app, ArmsModel& model, std::function<void()> read)
    : Page(tr_later("openarm.panel")), app_(app), model_(model), read_(std::move(read)), table_(model, [this](const ArmsModel::Joint& joint) { type(joint); }) {
  using srf_viz::tui::ActionItem;
  auto& mover = model_.mover();
  add<srf_viz::tui::ToggleItem>("m", tr_later("openarm.move"), [&mover] { return mover.driving(); }, [&mover](bool on) { on ? mover.start() : mover.halt(); });
  add<ActionItem>("space", tr_later("openarm.stop"), [&mover] { mover.halt(); });
  add<ActionItem>("h", tr_later("openarm.home"), [this] { home(); });
  add<ActionItem>("t", srf_viz::tui::LabelFn([this] { return srf_viz::i18n::text("openarm.torque_of", table_.chosen() == nullptr ? std::string("-") : table_.chosen()->name); }), [this] {
    if (const auto* joint = table_.chosen()) torque(joint->torque, joint->name);
  });
  add<ActionItem>("T", srf_viz::tui::LabelFn([this] { return std::string(srf_viz::tr(!model_.torque() ? "openarm.torque_all_unknown" : *model_.torque() ? "openarm.torque_all_on" : "openarm.torque_all_off")); }), [this] { torque(model_.torque(), {}); });
}

void ArmsPage::on_leave() { model_.mover().leave(); }

void ArmsPage::home() {
  auto& mover = model_.mover();
  if (mover.driving()) return mover.home();
  srf_viz::core::ConfirmSpec ask;  // 글자 하나는 잘못 누르기 쉽다
  ask.title = srf_viz::tr("openarm.home");
  ask.question = srf_viz::tr("openarm.home_sure");
  app_.ui().confirm(std::move(ask), [&mover](bool yes) {
    if (yes) mover.home();
  });
}

void ArmsPage::type(const ArmsModel::Joint& joint) {
  if (!joint.limits) return;
  if (!model_.mover().driving()) return model_.tell(srf_viz::tr("openarm.move_is_off"));
  const auto limits = *joint.limits;
  char now[32];
  std::snprintf(now, sizeof(now), "%.1f", joint.goal.value_or(joint.position) * limits.scale());
  srf_viz::core::InputSpec ask;
  ask.title = joint.name;
  ask.prompt = limits.unit();
  ask.initial = now;
  ask.validate = srf_viz::core::number_between(limits.lower * limits.scale(), limits.upper * limits.scale());
  app_.ui().input(std::move(ask), [&model = model_, name = joint.name, limits](const std::optional<std::string>& words) {
    if (words) model.mover().slide(name, std::stod(*words) / limits.scale());
  });
}

void ArmsPage::torque(std::optional<bool> now, const std::string& joint) {
  if (!now) return;
  if (!*now) return model_.mover().torque(true, joint);
  srf_viz::core::ConfirmSpec ask;
  ask.title = joint.empty() ? std::string(srf_viz::tr("openarm.torque_all_on")) : srf_viz::i18n::text("openarm.torque_of", joint);
  ask.question = srf_viz::tr(joint.empty() ? "openarm.let_go_all" : "openarm.let_go");
  ask.danger = true;
  app_.ui().confirm(std::move(ask), [&model = model_, joint](bool yes) {
    if (yes) model.mover().torque(false, joint);
  });
}

}  // namespace openarm::tui
