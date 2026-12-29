#include "viz/qt/arm_view/plan_player.hpp"

#include <QObject>

#include <algorithm>
#include <utility>

#include "srf_viz/core/i18n.hpp"
#include "viz/qt/arm_view/arm_ways.hpp"

namespace openarm::qt {
namespace {

double seconds_of(const ArmTeleop::Proposal& plan) { return plan.trajectory.points.empty() ? 0.0 : plan.trajectory.points.back().time_from_start; }

}  // namespace

PlanPlayer::PlanPlayer(ArmMover& mover, PlanBar& bar, std::function<void()> let_go) : mover_(mover), bar_(bar), let_go_(std::move(let_go)) {
  bar_.on_way = [this] { if (planned_ && planned_->phase != PlanBar::Phase::Going) ask(*planned_->arm); };
  bar_.on_play = [this] { play(); };
  bar_.on_seek = [this](double time) { if (planned_ && planned_->phase == PlanBar::Phase::Ready) planned_->time = time, planned_->playing = false; };
  bar_.on_execute = [this] { execute(); };
  bar_.on_cancel = [this] {
    if (planned_ && (planned_->sent || planned_->phase == PlanBar::Phase::Going)) mover_.halt();
    clear();
    let_go_();
  };
}

void PlanPlayer::ask(ArmHandle& arm) {
  if (!arm.goal()) return;
  const int turn = ++turns_;
  const bool straight = bar_.straight();
  planned_ = Planned{.turn = turn, .arm = &arm, .text = QObject::tr("openarm.planning"), .plan = {}, .way = {}};
  mover_.plan(arm.pose(arm.goal()->q), straight ? "srf_moveit/CartesianPlanner" : "srf_moveit/JointSpacePlanner", [this, turn, straight](ArmTeleop::Proposal plan) {
    if (mine(turn)) take(std::move(plan), straight);
  });
}

void PlanPlayer::take(ArmTeleop::Proposal plan, bool straight) {
  auto& now = *planned_;
  if (!plan.error.empty() || plan.trajectory.points.empty()) {
    now.phase = PlanBar::Phase::Failed;
    now.text = QString::fromStdString(srf_viz::i18n::text("openarm.no_plan", plan.error));
    return;
  }
  now.phase = PlanBar::Phase::Ready;
  now.text = QObject::tr(plan.straight ? "openarm.planned_straight" : straight ? "openarm.planned_instead" : "openarm.planned_joint");
  now.way = ArmWays::hand_way(plan.trajectory, *now.arm);
  now.plan = std::move(plan);
}

void PlanPlayer::play() {
  if (!planned_ || planned_->phase != PlanBar::Phase::Ready) return;
  if (!planned_->playing && planned_->time >= seconds_of(planned_->plan)) planned_->time = 0.0;
  planned_->playing = !planned_->playing;
}

void PlanPlayer::execute() {
  if (!planned_ || planned_->phase != PlanBar::Phase::Ready || planned_->sent) return;
  planned_->playing = false, planned_->sent = true;
  mover_.execute(planned_->plan, [this, turn = planned_->turn](const std::string& problem) {
    if (!mine(turn)) {  // 답이 오는 동안 그만두었다
      if (problem.empty()) mover_.halt();
      return;
    }
    planned_->sent = false;
    if (!problem.empty()) {
      planned_->text = QString::fromStdString(problem);
      return;
    }
    planned_->phase = PlanBar::Phase::Going;
    planned_->text = QObject::tr("openarm.going");
    planned_->arm->let_go();
  });
}

void PlanPlayer::step() {
  const auto now = Clock::now();
  const double passed = std::chrono::duration<double>(now - std::exchange(stepped_, now)).count();
  if (!planned_) return bar_.show_plan(std::nullopt);
  const double seconds = seconds_of(planned_->plan);
  if (planned_->phase == PlanBar::Phase::Going) {
    const auto run = mover_.runs().find(planned_->plan.controller);
    if (run == mover_.runs().end() || run->second.plan.id != planned_->plan.id) {
      planned_.reset();
      return bar_.show_plan(std::nullopt);
    }
    planned_->time = std::min(seconds, std::chrono::duration<double>(now - run->second.since).count());
  } else if (planned_->phase == PlanBar::Phase::Ready && planned_->playing) {
    planned_->time = std::min(seconds, planned_->time + passed);
    planned_->playing = planned_->time < seconds;
  }
  bar_.show_plan(PlanBar::Shown{QString::fromStdString(srf_viz::tr(("openarm." + planned_->arm->side()).c_str())), planned_->text, planned_->phase, planned_->time, seconds, planned_->playing});
}

std::optional<srf_manipulation::Joints> PlanPlayer::playing(const ArmHandle& arm) const {
  if (!planned_ || planned_->arm != &arm || planned_->phase != PlanBar::Phase::Ready) return std::nullopt;
  return ArmWays::at(planned_->plan.trajectory, planned_->time);
}

std::vector<srf_engine::msgs::Vector3> PlanPlayer::way() const { return planned_ && planned_->phase == PlanBar::Phase::Ready ? planned_->way : std::vector<srf_engine::msgs::Vector3>{}; }

}  // namespace openarm::qt
