#include "viz/web/arm_page.hpp"

#include <algorithm>
#include <utility>

#include "srf_viz/core/i18n.hpp"

namespace openarm {
namespace {

using srf_engine::Json;

constexpr std::chrono::minutes kGone{10};  // 안 움직이는 화면은 부르지 않는다: 계획을 띄워 놓고 오래 볼 수 있다

template <class List>
Json array(const List& list) {
  auto out = Json::array();
  for (const auto& one : list) out.push(one);
  return out;
}

template <class Map>
Json object(const Map& map) {
  auto out = Json::object();
  for (const auto& [key, value] : map) out[key] = value;
  return out;
}

srf_manipulation::Pose pose(const Json& values) {  // 숫자가 아닌 것은 뺀다: null 은 0 으로 읽힌다
  srf_manipulation::Pose out;
  if (!values.is_object()) return out;
  for (const auto& [joint, value] : values.as_object()) if (value.is_number()) out[joint] = value.as_double();
  return out;
}

}  // namespace

ArmPage::ArmPage(ArmTeleop& teleop) : teleop_(teleop), mover_(teleop, screen_) {
  connections_.push_back(mover_.told.connect([this](const std::string& text) { note_ = text; }));
  connections_.push_back(mover_.unreachable.connect([this](const std::vector<srf_manipulation::Pose>& poses) {
    for (const auto& one : poses) unreachable_.push(object(one));
  }));
}

Json ArmPage::turn(const srf_engine::net::AppFilter& to, const std::function<void(ArmPage&)>& act) {
  called_ = std::chrono::steady_clock::now();
  if (const auto app = srf_engine::net::to_string(to); app != app_) {
    app_ = app, heard_ = 0;
    planned_.clear();
    mover_.follow(to);
  }
  if (auto now = teleop_.states().of(to); now.count != heard_) {
    heard_ = now.count;
    mover_.hear(std::move(now.at), now.limits);
  }
  screen_.drain();  // tick 보다 먼저: 앞 걸음과 alive 의 답을 받아야 다음 것이 나간다
  mover_.tick();
  act(*this);
  return state();
}

bool ArmPage::gone() const { return std::chrono::steady_clock::now() - called_ > kGone; }

void ArmPage::plan(const Json& params) {
  mover_.plan(pose(params["goal"]), params["planner"].as_string(), [this, ask = params["ask"]](ArmTeleop::Proposal plan) {
    if (!plan.error.empty()) return answer(ask, plan.error);
    show(plan);
    answer(ask, "", plan.id);
    planned_[plan.controller] = std::move(plan);
  });
}

void ArmPage::execute(const Json& params) {
  const auto found = std::ranges::find(planned_, params["plan"].as_int(), [](const auto& one) { return one.second.id; });
  if (found == planned_.end()) return answer(params["ask"], srf_viz::tr("openarm.plan_again"));
  mover_.execute(found->second, [this, ask = params["ask"]](const std::string& problem) { answer(ask, problem); });
}

void ArmPage::answer(const Json& ask, const std::string& problem, std::int64_t plan) {
  auto out = Json::object();
  out["ask"] = ask;
  out["error"] = problem;
  if (plan != 0) out["plan"] = plan;
  answers_.push(std::move(out));
}

void ArmPage::show(const ArmTeleop::Proposal& plan) {
  if (!shown_.insert(plan.id).second) return;
  auto out = Json::object(), times = Json::array(), points = Json::array();
  for (const auto& point : plan.trajectory.points) times.push(point.time_from_start), points.push(array(point.positions));
  out["plan"] = plan.id;
  out["controller"] = plan.controller;
  out["joints"] = array(plan.trajectory.joint_names);
  out["seconds"] = plan.trajectory.points.back().time_from_start;
  out["straight"] = plan.straight;
  out["times"] = std::move(times);
  out["points"] = std::move(points);
  plans_.push(std::move(out));
}

Json ArmPage::state() {
  auto out = Json::object(), runs = Json::object();
  for (const auto& [controller, run] : mover_.runs()) {
    show(run.plan);
    auto one = Json::object();
    one["plan"] = run.plan.id;
    one["gone"] = std::chrono::duration<double>(ArmMover::Clock::now() - run.since).count();
    runs[controller] = std::move(one);
  }
  out["driving"] = mover_.driving();
  out["busy"] = mover_.busy();
  out["note"] = note_;
  out["goals"] = object(mover_.goals());
  out["runs"] = std::move(runs);
  out["plans"] = std::exchange(plans_, Json::array());
  out["answers"] = std::exchange(answers_, Json::array());
  out["unreachable"] = std::exchange(unreachable_, Json::array());
  return out;
}

}  // namespace openarm
