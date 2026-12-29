#include "engine/picking/arm_picker.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <utility>

namespace openarm_recycling {

namespace {
constexpr double kLook = 0.2;        // s: 내려가는 길을 보내기 이만큼 앞에 물건을 다시 본다. 길을 고치는 데 열에 아홉은 0.11 s 안이다
constexpr double kPlanning = 0.35;   // s: 길을 찾는 시간. 이보다 늦으면 다시 고른다
constexpr double kSoon = 1.0;        // s: 떠날 때가 이보다 멀면 아직 정하지 않는다: 그사이 물건은 구르고, 팔은 다른 것을 집을 수 있다. 만날 자리는 4 cm 걸음이라 느린 캔 (0.05 m/s) 의 한 걸음 0.8 s 보다 길어야 한다
constexpr double kEmpty = 0.0005;    // m: 이보다 더 닫혔으면 쥔 것이 없다. 빈손은 0.0001 안, 찌그러진 병의 접힌 데는 0.0014 부터 (시뮬레이터에서 잰 값)
constexpr double kPatience = 4.0;    // s: 통으로 가는 길이 막혔을 때 기다리는 시간
constexpr double kLetGo = 0.35;      // s: 손을 벌리고 물건이 떨어질 때까지
}  // namespace

ArmPicker::ArmPicker(std::string name, ArmClient& arm, const PickPlanner& planner, ItemSource& source) : name_(std::move(name)), arm_(arm), planner_(planner), source_(source) {}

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

bool ArmPicker::move(const Motion& motion, double begin, const std::stop_token& stop) {
  const auto why = arm_.move(motion, begin);
  if (why.empty()) {
    at_ = motion.points.back();
    return true;
  }
  refuse(why, stop);
  return false;
}

void ArmPicker::refuse(const std::string& why, const std::stop_token& stop) {
  ++refused_;
  std::printf("[%s] refused: %s\n", name_.c_str(), why.c_str()), std::fflush(stdout);
  for (const double end = arm_.now() + 1.0; !stop.stop_requested() && arm_.now() < end;) std::this_thread::sleep_for(std::chrono::milliseconds(2));  // 로봇이 섰으면 모든 길이 거절된다: 사람이 풀 때까지 천천히 묻는다
  at_ = arm_.resume();
}

void ArmPicker::run(const std::stop_token& stop) {
  while (!arm_.ready()) if (!wait_until(arm_.now() + 0.05, stop)) return;
  at_ = arm_.begin();
  arm_.measure_sag();
  arm_.grip(ArmClient::kOpen);
  while (!stop.stop_requested()) {
    if (const auto why = arm_.trouble(); !why.empty()) {
      if (!arm_.refused_late()) break;  // 로봇이 섰다 (E-STOP …): 풀리는 순간 팔이 저절로 가면 안 된다
      refuse(why, stop);
    }
    if (const auto pick = choose()) {
      carry_out(*pick, stop);
      continue;
    }
    if (at_ != planner_.wait()) {
      const auto back = planner_.go(at_, planner_.wait(), arm_.pose());
      if (back && move(*back, arm_.now() + arm_.lag(), stop)) wait_until(arm_.now() + back->end(), stop);
    }
    wait_until(arm_.now() + 0.1, stop);
  }
  if (const auto why = arm_.trouble(); !why.empty()) ++stopped_, std::printf("[%s] ends: %s\n", name_.c_str(), why.c_str()), std::fflush(stdout);
}

std::optional<BeltItem> ArmPicker::look(const std::string& name) const {
  for (auto& item : source_.items()) if (item.name == name) return std::move(item);
  return std::nullopt;
}

std::optional<Pick> ArmPicker::choose() const {
  auto items = source_.items();
  std::sort(items.begin(), items.end(), [](const auto& a, const auto& b) { return a.center.translation.x > b.center.translation.x; });  // 먼저 지나가 버릴 것부터
  const auto pose = arm_.pose();
  for (const auto& item : items) {
    if (!planner_.takes(item.kind) || item.name == last_ || !planner_.near(item)) continue;
    const double earliest = arm_.now() + kPlanning + arm_.lag();
    auto pick = planner_.pick(item, items, at_, pose, earliest);
    if (pick && arm_.now() < pick->start - arm_.lag() && pick->start < arm_.now() + kSoon) return pick;
  }
  return std::nullopt;
}

void ArmPicker::carry_out(const Pick& planned, const std::stop_token& stop) {
  auto& count = counts_[planned.item.kind];
  if (!wait_until(planned.start - arm_.lag(), stop)) return;
  arm_.grip(ArmClient::kOpen);
  if (!move(planned.approach, planned.start, stop) || !wait_until(planned.grasp_at - arm_.lag() - kLook, stop)) return;
  // 그새 구르거나 밀렸으면 고쳐 내려간다
  const auto seen = look(planned.item.name);
  const auto pick = seen ? planner_.again(planned, *seen, arm_.pose()) : std::nullopt;
  if (!pick) {
    ++count.gone;
    return;
  }
  if (!wait_until(pick->grasp_at - arm_.lag(), stop)) return;
  last_ = pick->item.name;
  source_.tried(last_);
  ++count.tried;
  arm_.measure_sag();
  if (!move(pick->grasp, pick->grasp_at, stop)) return;
  for (bool touched = false; !touched && arm_.now() < pick->close_at;) {
    if (!wait_until(arm_.now() + 0.01, stop)) return;
    const auto item = look(last_);
    const auto place = item ? planner_.place(*pick, *item, arm_.pose(), arm_.now()) : HandPlace{0.0, 1.0};
    if (touched = place.above <= 0.0; touched && place.beside > 0.0) ++count.beside;
  }
  if (!wait_until(pick->close_at, stop)) return;
  arm_.grip(0.0);
  auto bring = planner_.deliver(*pick, at_, arm_.pose());
  if (!wait_until(pick->grasp_at + pick->grasp.end(), stop)) return;
  if (arm_.finger() < kEmpty) {
    ++count.empty;
    arm_.grip(ArmClient::kOpen);
    return;
  }
  arm_.measure_sag();
  for (const double until = arm_.now() + kPatience; !bring && arm_.now() < until && wait_until(arm_.now() + 0.2, stop);) bring = planner_.deliver(*pick, at_, arm_.pose());  // 다른 팔이 비킬 때까지
  if (bring && move(*bring, arm_.now() + arm_.lag(), stop)) {
    if (!wait_until(arm_.now() + bring->end(), stop)) return;
    arm_.finger() < kEmpty ? ++count.lost : ++count.brought;
  } else {
    ++count.stuck;
  }
  arm_.grip(ArmClient::kOpen);  // 길이 없으면 벨트 위에서 놓는다: 다음 로봇이 집는다
  wait_until(arm_.now() + kLetGo, stop);
}

}  // namespace openarm_recycling
