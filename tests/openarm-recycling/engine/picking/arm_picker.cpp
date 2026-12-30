#include "engine/picking/arm_picker.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <exception>
#include <utility>

namespace openarm_recycling {

namespace {
constexpr double kLook = 0.45;       // s: 내려가기 이만큼 앞에 물건을 다시 본다: 길을 고치고 제어기가 다 보는 데 걸리는 시간
constexpr double kStill = 0.3;       // s: 길이 끝나고 이만큼 지나면 팔이 섰다. 처짐은 선 팔에서 잰다: 가는 팔에서 재면 늦음이 섞인다
constexpr double kPlanning = 0.35;   // s: 길을 찾는 시간. 이보다 늦으면 다시 고른다
constexpr double kSoon = 1.0;        // s: 떠날 때가 이보다 멀면 아직 정하지 않고 잡아만 둔다: 그사이 물건은 구르고, 팔은 다른 것을 집을 수 있다. 만날 자리는 4 cm 걸음이라 느린 캔 (0.05 m/s) 의 한 걸음 0.8 s 보다 길어야 한다
constexpr double kRecheck = 0.25;    // s: 잡아 둔 길을 떠나기 이만큼 앞에 다시 본다
constexpr double kEmpty = 0.0005;    // m: 이보다 더 닫혔으면 쥔 것이 없다. 빈손은 0.0001 안, 찌그러진 병의 접힌 데는 0.0014 부터 (시뮬레이터에서 잰 값)
constexpr double kPatience = 4.0;    // s: 통으로 가는 길이 막혔을 때 기다리는 시간
constexpr double kLetGo = 0.35;      // s: 손을 벌리고 물건이 떨어질 때까지
}  // namespace

ArmPicker::ArmPicker(std::string name, ArmClient& arm, const PickPlanner& planner, ItemSource& source, SharedMiddle& middle, const PickPlanner* whole, const PickStyle& style) : name_(std::move(name)), arm_(arm), planner_(planner), source_(source), middle_(middle), whole_(whole), style_(style) {}

void ArmPicker::start() {
  thread_ = std::jthread([this](const std::stop_token& stop) { run(stop); });
}

void ArmPicker::stop() {
  thread_.request_stop();
  if (thread_.joinable()) thread_.join();
}

bool ArmPicker::wait_until(double time, const std::stop_token& stop) const {
  const auto going = [&] { return !stop.stop_requested() && arm_.trouble().empty(); };
  while (going() && arm_.now() < time) std::this_thread::sleep_for(std::chrono::milliseconds(2));
  return going();
}

bool ArmPicker::move(const Motion& motion, const std::stop_token& stop, double when) {
  const auto why = arm_.move(motion, when);
  if (why.empty()) {
    at_ = motion.points.back(), arrives_ = std::max(when, arm_.now()) + motion.end();
    return true;
  }
  if (!arm_.stopped()) refuse(why, stop);
  return false;
}

void ArmPicker::refuse(const std::string& why, const std::stop_token& stop) {
  ++refused_;
  std::printf("[%s] refused: %s\n", name_.c_str(), why.c_str()), std::fflush(stdout);
  for (const double end = arm_.now() + 1.0; !stop.stop_requested() && !arm_.stopped() && arm_.now() < end;) std::this_thread::sleep_for(std::chrono::milliseconds(2));
  if (!arm_.stopped()) at_ = arm_.resume();
}

void ArmPicker::run(const std::stop_token& stop) {
  std::string why;
  try {
    work(stop);
    why = arm_.trouble();
  } catch (const std::exception& error) {  // 제어기의 App 이 사라졌다 …
    why = error.what();
    arm_.halt();
  }
  if (!why.empty()) ++stopped_, std::printf("[%s] ends: %s\n", name_.c_str(), why.c_str()), std::fflush(stdout);
}

void ArmPicker::work(const std::stop_token& stop) {
  while (!arm_.ready()) if (!wait_until(arm_.now() + 0.05, stop)) return;
  arm_.measure_sag();
  at_ = arm_.begin();
  arm_.grip(ArmClient::kOpen);
  while (!stop.stop_requested()) {
    if (arm_.stopped()) break;  // 풀리는 순간 팔이 저절로 가면 안 된다
    if (const auto why = arm_.trouble(); !why.empty()) refuse(why, stop);
    leave_middle();  // 멈춘 팔은 여기까지 안 온다: 빌린 채로 끝난다
    auto pick = depart(stop);
    Doing stands = Doing::Keeps;
    if (!pick && !kept_) doing_ = Doing::Plans, pick = choose(stands);
    if (pick) {
      kept_.reset();
      const double began = arm_.now();
      carry_out(*pick, stop);
      worked_ += arm_.now() - began;
      continue;
    }
    if (!kept_ && at_ != planner_.wait()) {
      const auto back = here().go(at_, planner_.wait(), arm_.pose());
      if (back && move(*back, stop)) doing_ = Doing::Returns, wait_until(arm_.now() + back->end(), stop);
    }
    doing_ = stands;
    wait_until(arm_.now() + 0.1, stop);
  }
}

void ArmPicker::leave_middle() {
  constexpr double kArrived = 0.3;  // s: 팔은 시킨 것보다 0.14 s 늦는다
  if (middle_.held_by(this) && arm_.now() > arrives_ + kArrived && planner_.allows(at_) && planner_.allows(planner_.of(arm_.pose()))) middle_.give_back(this);
}

std::optional<Pick> ArmPicker::depart(const std::stop_token& stop) {
  if (!kept_ || arm_.now() < kept_->pick.start - kSoon) return std::nullopt;
  const auto kept = *std::exchange(kept_, std::nullopt);
  if (arm_.now() < kept.pick.start - kRecheck && !wait_until(kept.pick.start - kRecheck, stop)) return std::nullopt;
  auto pick = at_ == kept.from ? kept.planner->still(kept.pick, source_.items(), at_, arm_.pose()) : std::nullopt;
  if (!pick || arm_.now() >= pick->start || (kept.planner == whole_ && !middle_.borrow(this))) return ++dropped_, std::nullopt;
  if (kept.planner == whole_) ++borrowed_;
  return ++kept_picks_, pick;
}

std::vector<BeltItem> ArmPicker::wanted(std::vector<BeltItem> items) const {
  std::erase_if(items, [&](const auto& item) { return !planner_.takes(item.kind) || !planner_.near(item) || (item.name == last_ && !style_.retry); });
  std::sort(items.begin(), items.end(), [](const auto& a, const auto& b) { return a.center.translation.x > b.center.translation.x; });
  return items;
}

std::optional<Pick> ArmPicker::choose(Doing& why) {
  const auto items = source_.items();
  const auto pose = arm_.pose();
  const auto order = wanted(items);
  why = order.empty() ? Doing::NoItem : Doing::NoWay;
  for (const bool daring : {false, true}) {  // 제대로 쥘 길이 하나도 없을 때만 놓칠 만한 것으로 간다
    if (daring && !style_.retry && !style_.thin && !style_.crests) break;
    for (const auto& item : order) {
      if (!daring && item.name == last_) continue;
      const auto soon = [&](const PickPlanner& planner) {
        auto pick = planner.pick(item, items, at_, pose, arm_.now() + kPlanning, style_.early && &planner == &planner_, daring);  // 가운데를 빌린 채로는 안 기다린다
        if (!pick || arm_.now() >= pick->start) return std::optional<Pick>();
        if (pick->start < arm_.now() + kSoon) return pick;
        if (style_.keep && !daring && !middle_.held_by(this)) kept_ = {*pick, &planner, at_};
        return std::optional<Pick>();
      };
      if (auto pick = soon(here())) return pick;
      if (kept_) return why = Doing::Keeps, std::nullopt;
      if (!middle_.free()) {
        if (!middle_.held_by(this) && middle_.half() > 0.0) why = Doing::OtherArm;
        continue;
      }
      if (auto pick = soon(*whole_); pick && middle_.borrow(this)) return ++borrowed_, pick;
      if (kept_) return why = Doing::Keeps, std::nullopt;
    }
  }
  return std::nullopt;
}

void ArmPicker::carry_out(const Pick& planned, const std::stop_token& stop) {
  auto& count = counts_[planned.item.kind];
  doing_ = Doing::Goes;
  if (arm_.now() > arrives_ + kStill) arm_.measure_sag();
  arm_.grip(ArmClient::kOpen);
  if (!move(planned.approach, stop, planned.start) || !wait_until(planned.grasp_at - kLook, stop)) return;
  // 그새 구르거나 밀렸으면 고쳐 내려간다
  const auto items = source_.items();
  const auto seen = std::find_if(items.begin(), items.end(), [&](const auto& item) { return item.name == planned.item.name; });
  const auto pick = seen != items.end() ? here().again(planned, *seen, arm_.pose()) : std::nullopt;
  if (!pick) {
    ++count.gone;
    return;
  }
  last_ = pick->item.name;
  source_.tried(last_);
  ++count.tried;
  if (!move(pick->grasp, stop, pick->grasp_at) || !wait_until(pick->grasp_at, stop)) return;
  doing_ = Doing::Descends;
  if (!wait_until(pick->close_at, stop)) return;
  arm_.grip(0.0), doing_ = Doing::Closes;
  auto bring = here().deliver(*pick, at_, arm_.pose());
  if (!wait_until(pick->lift_at, stop)) return;
  doing_ = Doing::Lifts;
  if (!wait_until(pick->grasp_at + pick->grasp.end(), stop)) return;
  if (arm_.finger() < kEmpty) {
    ++count.empty;
    arm_.grip(ArmClient::kOpen);
    return;
  }
  arm_.measure_sag();
  if (!bring) doing_ = Doing::OtherArm;
  for (const double until = arm_.now() + kPatience; !bring && arm_.now() < until && wait_until(arm_.now() + 0.2, stop);) bring = here().deliver(*pick, at_, arm_.pose());  // 다른 팔이 비킬 때까지
  doing_ = Doing::Carries;
  if (bring && move(*bring, stop)) {
    if (!wait_until(arm_.now() + bring->end(), stop)) return;
    arm_.finger() < kEmpty ? ++count.lost : ++count.brought;
  } else {
    ++count.stuck;
  }
  doing_ = Doing::LetsGo;
  arm_.grip(ArmClient::kOpen);  // 길이 없으면 벨트 위에서 놓는다: 다음 로봇이 집는다
  wait_until(arm_.now() + kLetGo, stop);
}

}  // namespace openarm_recycling