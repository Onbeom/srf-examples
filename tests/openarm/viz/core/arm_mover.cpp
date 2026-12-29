#include "viz/core/arm_mover.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <utility>

#include "srf_engine/net/publish_target_scope.hpp"
#include "srf_viz/core/i18n.hpp"

namespace openarm {
namespace {

constexpr const char* kJointPath = "srf_moveit/JointSpacePlanner";
constexpr std::chrono::milliseconds kSend{200};
constexpr double kStep = 0.5;                       // s: 다음 걸음이 올 때까지보다 길다. 걸음 사이에 팔이 서지 않는다
constexpr std::chrono::milliseconds kSettle{1500};  // 마지막 걸음 뒤 이만큼 지나면 다 왔다: 팔은 무게만큼 그 조금 아래에 선다

double speed_of(const JointLimits& limits) { return limits.linear ? 0.05 : 0.5; }  // m/s, rad/s: 팔이 받는 것의 반 (configs/arms.yaml)

std::string refused(const std::string& why) { return srf_viz::i18n::text("openarm.refused", why); }

}  // namespace

ArmMover::ArmMover(ArmTeleop& teleop, srf_viz::core::Dispatcher& screen) : teleop_(teleop), screen_(screen) {}

ArmMover::~ArmMover() { closing_ = true; }

template <class Work, class Done>
void ArmMover::ask(srf_viz::core::Worker& lane, Work work, Done done) {
  lane.submit([this, to = arms_, guard = lifetime_.guard(), work = std::move(work), done = std::move(done)]() mutable {
    srf_engine::net::detail::call_stop() = &closing_;
    std::optional<decltype(work())> answer;
    std::string error;
    try {
      const srf_engine::net::detail::PublishTargetScope scope(to);
      answer = work();
    } catch (const std::exception& problem) {
      error = srf_viz::i18n::local_message(problem);
    }
    screen_.post([guard, done = std::move(done), answer = std::move(answer), error = std::move(error)]() mutable {
      if (guard.alive()) done(std::move(answer), error);
    });
  });
}

void ArmMover::follow(srf_engine::net::AppFilter arms) {
  leave();
  ++seen_;
  arms_ = std::move(arms);
  at_.clear(), limits_.clear();
  heard_ = {};
}

void ArmMover::hear(srf_manipulation::Pose at, const std::map<std::string, JointLimits>& limits) {
  at_ = std::move(at), limits_ = limits;
  heard_ = Clock::now();
}

void ArmMover::take(std::int64_t token) {
  token_ = token;
  ++turn_;
  goals_.clear(), last_.clear(), runs_.clear(), poses_.clear();
}

void ArmMover::start() { start({}); }

void ArmMover::start(std::function<void()> then) {
  tell("");
  ask(control_, [&teleop = teleop_] { return teleop.start(); }, [this, turn = ++turn_, then = std::move(then)](std::optional<ArmTeleop::Drive> drive, const std::string& error) {
    if (turn != turn_) return;
    if (!drive) return tell(error);
    if (drive->controllers.empty()) return tell(srf_viz::tr("openarm.read_only"));
    controllers_ = std::move(drive->controllers);
    take(drive->token);
    if (then) then();
  });
}

void ArmMover::halt() { halt({}); }

void ArmMover::halt(std::function<void()> then) {
  take(0);
  tell("");
  ask(control_, [&teleop = teleop_] { return teleop.stop(); }, [this, then = std::move(then)](std::optional<std::string> failed, const std::string& error) {
    if (!failed || !failed->empty()) tell(srf_viz::i18n::text("openarm.not_stopped", failed ? *failed : error));
    if (then) then();
  });
}

void ArmMover::leave() {
  if (driving()) return halt();
  ++turn_;
}

void ArmMover::torque(bool on, const std::string& joint) {
  if (!on && driving())  // 떨어지는 관절에 맞서 가지 않는다
    return halt([this, joint, seen = seen_] {
      if (seen == seen_) torque(false, joint);
    });
  if (!on) ++turn_;
  tell("");
  ask(slow_, [&teleop = teleop_, on, joint] { return teleop.torque(on, joint); }, [this](std::optional<std::string> failed, const std::string& error) {
    if (!failed || !failed->empty()) tell(srf_viz::i18n::text("openarm.torque_failed", failed ? *failed : error));
  });
}

void ArmMover::home() {
  if (!driving()) return start([this] { home(); });
  poses_.clear(), troubles_.clear();
  for (const auto& [controller, joints] : controllers_) {
    srf_manipulation::Pose pose;
    bool there = true;
    for (const auto& joint : joints) {
      const auto limits = limits_.find(joint);
      const auto now = at_.find(joint);
      if (limits == limits_.end() || limits->second.linear || now == at_.end()) break;
      pose[joint] = std::clamp(0.0, limits->second.lower, limits->second.upper);
      there = there && std::abs(now->second) < limits->second.near();
    }
    if (pose.size() == joints.size() && !there) poses_.push_back(std::move(pose));
  }
  home_next(++homing_);
}

// 팔마다 차례로. 곧장 가지 않고 계획한다: 몸을 돌아서 간다
void ArmMover::home_next(int homing) {
  if (poses_.empty()) {
    if (!troubles_.empty()) tell(refused(troubles_));
    return;
  }
  auto goal = std::move(poses_.front());
  poses_.pop_front();
  srf_manipulation::Pose start;
  for (const auto& [joint, to] : goal) {
    const auto now = at_.find(joint);
    if (now == at_.end()) return tell(srf_viz::tr("openarm.waiting"));
    start[joint] = now->second;
  }
  ask(slow_, [&teleop = teleop_, start = std::move(start), goal = std::move(goal)] { return teleop.plan(start, goal, kJointPath); },
      [this, homing, token = token_](std::optional<ArmTeleop::Proposal> plan, const std::string& error) {
        if (token != token_ || homing != homing_) return;  // 계획하는 동안 멈췄다
        if (!plan || !plan->error.empty()) {
          troubles_ += (troubles_.empty() ? "" : " · ") + (plan ? plan->error : error);
          return home_next(homing);
        }
        execute(std::move(*plan), [this, homing] { if (homing == homing_) home_next(homing); });
      });
}

void ArmMover::execute(ArmTeleop::Proposal plan, std::function<void()> then) {
  const auto controller = plan.controller;
  const auto id = plan.id;
  ask(moves_, [&teleop = teleop_, token = token_, controller, id] { return teleop.execute(token, controller, id); },
      [this, token = token_, plan = std::move(plan), then = std::move(then)](std::optional<ArmTeleop::Answer> answer, const std::string& error) mutable {
        if (token != token_) return;
        if (answer && answer->taken) return take(0), tell(srf_viz::tr("openarm.taken"));
        if (!answer || !answer->error.empty()) return tell(refused(answer ? answer->error : error));
        for (const auto& joint : plan.trajectory.joint_names) goals_.erase(joint);
        last_.erase(plan.controller);
        const auto name = plan.controller;
        runs_[name] = {std::move(plan)};
        tell("");
        if (then) then();
      });
}

void ArmMover::slide(const std::string& joint, double to) {
  if (!driving() || !std::isfinite(to)) return;
  const auto limits = limits_.find(joint);
  if (limits == limits_.end()) return;
  for (const auto& [controller, joints] : controllers_) {
    if (std::ranges::find(joints, joint) == joints.end() || !std::ranges::all_of(joints, [this](const auto& name) { return at_.contains(name) && limits_.contains(name); })) continue;
    runs_.erase(controller);  // 첫 걸음이 가던 궤적을 대신한다
    last_.erase(controller);
    for (const auto& name : joints) goals_.try_emplace(name, at_.at(name));
    goals_[joint] = std::clamp(to, limits->second.lower, limits->second.upper);
  }
}

std::optional<double> ArmMover::goal(const std::string& joint) const {
  for (const auto& [controller, run] : runs_) {
    const auto& names = run.plan.trajectory.joint_names;
    if (const auto at = std::ranges::find(names, joint); at != names.end()) return run.plan.trajectory.points.back().positions[static_cast<std::size_t>(at - names.begin())];
  }
  const auto found = goals_.find(joint);
  return found == goals_.end() ? std::nullopt : std::optional(found->second);
}

void ArmMover::tick() {
  if (!driving()) return;
  if (Clock::now() - heard_ > kSilent) {  // 팔이 사라졌다: 돌아왔을 때 저절로 움직이면 안 된다
    if (goals_.empty() && runs_.empty()) return;
    halt();
    return tell(srf_viz::tr("openarm.lost"));
  }
  alive();
  if (Clock::now() - sent_ < kSend) return;
  sent_ = Clock::now();
  send();
}

void ArmMover::alive() {
  if (runs_.empty() || asking_) return;
  asking_ = true;
  std::map<std::string, std::int64_t> asked;
  for (const auto& [controller, run] : runs_) asked[controller] = run.plan.id;
  ask(moves_, [&teleop = teleop_, token = token_] { return teleop.alive(token); }, [this, token = token_, asked = std::move(asked)](std::optional<ArmTeleop::Progress> progress, const std::string& error) {
    asking_ = false;
    if (token != token_) return;
    if (!progress) return take(0), tell(refused(error));
    if (progress->taken) return take(0), tell(srf_viz::tr("openarm.taken"));
    for (const auto& [controller, id] : asked) {
      const auto run = runs_.find(controller);
      const auto going = progress->running.find(controller);
      if (run == runs_.end() || run->second.plan.id != id || (going != progress->running.end() && going->second)) continue;
      runs_.erase(run);
      if (const auto why = progress->errors.find(controller); why != progress->errors.end()) ++homing_, tell(refused(why->second));  // E-STOP 을 푼 뒤 다른 팔이 저절로 가면 안 된다
    }
  });
}

void ArmMover::send() {
  for (const auto& [controller, joints] : controllers_)
    if (goals_.contains(joints.front()) && !sending_.contains(controller)) step(controller, joints);
}

// 아직 다 안 온 제어기의 한 걸음. 관절들은 함께 닿는다
void ArmMover::step(const std::string& controller, const std::vector<std::string>& joints) {
  const auto stand = [this, &controller, &joints] {
    last_.erase(controller);
    for (const auto& joint : joints) goals_.erase(joint);  // 막대가 다시 팔을 따라간다
  };
  double whole = 0.0;
  bool there = true;
  for (const auto& joint : joints) {
    if (!at_.contains(joint) || !limits_.contains(joint)) return stand();
    const auto& limits = limits_.at(joint);
    const double left = std::abs(goals_.at(joint) - at_.at(joint));
    whole = std::max(whole, left / speed_of(limits));
    there = there && left < limits.near();
  }
  const auto last = last_.find(controller);
  if (there || (last != last_.end() && Clock::now() - last->second > kSettle)) return stand();
  const double part = whole > kStep ? kStep / whole : 1.0;
  if (part < 1.0) last_.erase(controller);
  else last_.try_emplace(controller, Clock::now());
  std::vector<double> positions;
  for (const auto& joint : joints) positions.push_back(at_.at(joint) + (goals_.at(joint) - at_.at(joint)) * part);
  sending_.insert(controller);
  ask(moves_, [&teleop = teleop_, token = token_, controller, positions = std::move(positions), seconds = std::max(0.1, whole * part)] { return teleop.move(token, controller, positions, seconds); },
      [this, token = token_, controller, joints](std::optional<ArmTeleop::Answer> answer, const std::string& error) {
        sending_.erase(controller);
        if (token != token_) return;
        if (!answer) return take(0), tell(refused(error));
        if (answer->taken) return take(0), tell(srf_viz::tr("openarm.taken"));
        if (answer->error.empty()) return tell("");
        last_.erase(controller);  // 막대는 끝났다: E-STOP 을 푼 뒤 저절로 움직이면 안 된다
        for (const auto& joint : joints) goals_.erase(joint);
        tell(refused(answer->error));
      });
}

}  // namespace openarm
