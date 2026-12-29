#include "viz/tui/arms_table.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "srf_viz/core/i18n.hpp"
#include "srf_viz/tui/style.hpp"

namespace openarm::tui {

using namespace ftxui;
using srf_viz::core::Tone;
using srf_viz::tui::tone_style;

namespace {

constexpr int kBeside = 104;  // 이보다 넓으면 두 팔을 나란히
constexpr int kText = 42;     // 막대 말고 한 줄이 쓰는 폭

Element right(const std::string& words, int width) { return hbox({filler(), text(words)}) | size(WIDTH, EQUAL, width); }

}  // namespace

std::string ArmsTable::hints() const { return srf_viz::tr("openarm.table_keys"); }

const ArmsModel::Joint* ArmsTable::chosen() const {
  const auto& joints = model_.joints();
  return joints.empty() ? nullptr : &joints[std::min(at_, joints.size() - 1)];
}

bool ArmsTable::on_key(const srf_viz::core::Key& key) {
  if (key == "space") return model_.mover().halt(), true;  // 오른쪽 칸을 접어 두어도 팔은 선다
  const auto& joints = model_.joints();
  const auto* joint = chosen();
  if (joint == nullptr) return false;
  at_ = static_cast<std::size_t>(joint - joints.data());
  if (key == "up" || key == "down") {
    at_ = (at_ + (key == "down" ? 1 : joints.size() - 1)) % joints.size();
  } else if (key == "o") {
    const auto other = std::ranges::find_if(joints, [joint](const auto& one) { return one.side != joint->side && one.label == joint->label; });
    if (other != joints.end()) at_ = static_cast<std::size_t>(other - joints.begin());
  } else if (key == "left" || key == "right") {
    nudge(*joint, key == "right" ? 1.0 : -1.0);
  } else if (key == "shift+left" || key == "shift+right") {
    nudge(*joint, key == "shift+right" ? 5.0 : -5.0);
  } else if (key == "enter") {
    type_(*joint);
  } else {
    return false;
  }
  return true;
}

void ArmsTable::nudge(const ArmsModel::Joint& joint, double by) {
  if (!model_.mover().driving()) return model_.tell(srf_viz::tr("openarm.move_is_off"));
  if (joint.limits) model_.mover().slide(joint.name, model_.mover().goal(joint.name).value_or(joint.position) + by / joint.limits->scale());  // 표의 값은 0.1 초마다 바뀐다: 그 사이 또 누른 것을 잃지 않게
}

Element ArmsTable::row(const ArmsModel::Joint& joint, int width, bool chosen) const {
  const int cells = std::max(4, width - kText);
  std::string bar;
  if (joint.limits && joint.limits->upper > joint.limits->lower) {
    const auto cell = [&](double value) { return std::clamp(static_cast<int>(std::lround((value - joint.limits->lower) / (joint.limits->upper - joint.limits->lower) * (cells - 1))), 0, cells - 1); };
    const int now = cell(joint.position), to = joint.goal ? cell(*joint.goal) : -1;
    for (int i = 0; i < cells; ++i) bar += i == now ? "●" : i == to ? "◆" : "─";
  }
  auto name = hbox({text(chosen ? "❯ " : "  "), text(joint.label) | size(WIDTH, EQUAL, 8), right(joint.value(), 10), text(" ")});
  if (chosen) name = name | inverted | color(Color::Cyan);
  Elements parts{name, text(" "), text(bar) | color(Color::Cyan) | size(WIDTH, EQUAL, cells), text(" "), right(joint.load(), 10) | tone_style(joint.load_tone()), text(" "),
                 text(!joint.torque ? "-" : srf_viz::tr(*joint.torque ? "openarm.torque_on" : "openarm.torque_off")) | tone_style(!joint.torque ? Tone::Dim : *joint.torque ? Tone::Good : Tone::Warn)};
  auto line = hbox(std::move(parts)) | size(WIDTH, EQUAL, width);
  return joint.error.empty() ? line : vbox({line, text("    E " + joint.error) | tone_style(Tone::Error)});
}

Element ArmsTable::render(const srf_viz::tui::RenderContext& context) {
  const bool beside = context.width >= kBeside;
  const int width = beside ? (context.width - 3) / 2 : context.width;
  std::vector<std::pair<std::string, Elements>> sides;
  const auto* picked = chosen();
  for (const auto& joint : model_.joints()) {
    if (sides.empty() || sides.back().first != joint.side) sides.push_back({joint.side, {text("  " + std::string(srf_viz::tr(("openarm." + joint.side).c_str()))) | bold | color(Color::Cyan)}});
    sides.back().second.push_back(row(joint, width, &joint == picked && context.focused));
  }
  Elements blocks;
  for (auto& [side, rows] : sides) {
    if (!blocks.empty()) blocks.push_back(beside ? text(" │ ") | dim : text(""));
    blocks.push_back(vbox(std::move(rows)));
  }
  auto table = beside ? hbox(std::move(blocks)) : vbox(std::move(blocks));
  if (model_.silent()) table = table | dim;

  const auto link = model_.link(), trouble = model_.trouble();
  const auto torque = model_.torque();
  Elements all{hbox({text("● " + link.text) | tone_style(link.tone), text("    "),
                     text(std::string(srf_viz::tr("openarm.move")) + ": " + srf_viz::tr(model_.mover().driving() ? "openarm.torque_on" : "openarm.torque_off")) | tone_style(model_.mover().driving() ? Tone::Good : Tone::Dim), text("    "),
                     text(srf_viz::tr(!torque ? "openarm.torque_all_unknown" : *torque ? "openarm.torque_all_on" : "openarm.torque_all_off")) | tone_style(!torque ? Tone::Dim : *torque ? Tone::Good : Tone::Warn)}),
               text("")};
  all.push_back(std::move(table));
  all.push_back(text(""));
  if (!trouble.text.empty()) all.push_back(paragraph(trouble.text) | tone_style(trouble.tone));
  if (!model_.note().empty()) all.push_back(paragraph(model_.note()) | tone_style(Tone::Error));
  return vbox(std::move(all));
}

}  // namespace openarm::tui
