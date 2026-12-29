#include "viz/web/arm_teleop.hpp"

#include <exception>
#include <stdexcept>
#include <utility>

namespace openarm {
namespace {

using srf_engine::Json;

constexpr std::chrono::milliseconds kSilent{500};

Json refused(const std::string& why) {
  auto reply = Json::object();
  reply["error"] = why;
  return reply;
}

Json taken() {
  auto reply = Json::object();
  reply["taken"] = true;
  return reply;
}

template <class List>
Json array(const List& list) {
  auto out = Json::array();
  for (const auto& one : list) out.push(one);
  return out;
}

}  // namespace

std::vector<srf_engine::Remapping> ArmTeleop::remappings(const ArmsConfig& arms) {
  std::vector<srf_engine::Remapping> out;
  for (const auto& [name, controller] : arms.controllers()) {
    if (controller.tip.empty()) continue;
    for (auto& one : PlannedArm::remappings(name)) out.push_back(std::move(one));
  }
  return out;
}

ArmTeleop::ArmTeleop(srf_engine::Context& context, const ArmsConfig& arms, const ArmCheck* check, srf_engine::LifecycleServiceClient* phones)
    : context_(context), node_(context, "openarm_teleop"), check_(check), arms_torque_(context, "openarm"), phones_(phones) {
  // 스레드가 없으면 콜백이 연결을 읽는 스레드에서 돈다: mutex_ 를 쥔 move 는 답을, 그 스레드는 mutex_ 를 기다려 연결이 끊기고 멈추기도 그동안 안 된다
  if (context.executor().inline_mode()) throw std::invalid_argument("ArmTeleop needs an App with executor_threads > 0");
  node_.subscribe<srf_engine::msgs::JointState>("joint_states", [this](const srf_engine::msgs::JointState& state) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (std::size_t i = 0; i < state.name.size() && i < state.position.size(); ++i) now_[state.name[i]] = state.position[i];
  });
  for (const auto& [name, controller] : arms.controllers()) arms_[name] = std::make_unique<PlannedArm>(context, name, controller, arms.root_frame());
  node_.create_wall_timer(0.1, [this] { watch(); });
}

ArmTeleop::~ArmTeleop() { node_.shutdown(); }  // watch() 가 팔을 만지기 전에

void ArmTeleop::add_rpc(srf_viz::web::WebRpc& rpc) {
  using Notify = srf_viz::web::WebRpc::Notify;
  rpc.add("openarm/start", [this](const Json&, const Notify&) { return start(); });
  rpc.add("openarm/move", [this](const Json& params, const Notify&) { return move(params); });
  rpc.add("openarm/plan", [this](const Json& params, const Notify&) { return plan(params); }, true);  // 몇 초 걸릴 수 있다: 멈추기가 기다리지 않게
  rpc.add("openarm/execute", [this](const Json& params, const Notify&) { return execute(params); });
  rpc.add("openarm/alive", [this](const Json& params, const Notify&) { return alive(params); });
  rpc.add("openarm/torque", [this](const Json& params, const Notify&) { return torque(params); }, true);
  rpc.add("openarm/stop", [this](const Json&, const Notify&) { return stop(); });
}

Json ArmTeleop::start() {
  std::lock_guard<std::mutex> lock(mutex_);
  auto reply = Json::object(), open = Json::object();
  for (const auto& [name, arm] : arms_) {
    arm->goals().forget();  // 앞 화면의 걸음이 어떻게 끝났는지는 이 화면의 일이 아니다
    if (arm->goals().has_arm()) open[name] = array(arm->joints());
  }
  reply["token"] = ++token_;
  reply["controllers"] = open;
  return reply;
}

Json ArmTeleop::move(const Json& params) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (params["token"].as_int() != token_) return taken();
  auto& goals = arms_.at(params["controller"].as_string())->goals();
  std::vector<double> positions;
  for (const auto& position : params["positions"].as_array()) {
    if (!position.is_number()) return refused("a joint has no position");  // null 은 0 으로 읽힌다: 그 관절이 0 으로 간다
    positions.push_back(position.as_double());
  }
  auto why = goals.refused();
  if (why.empty()) why = goals.step(std::move(positions), params["seconds"].as_double());
  if (!why.empty()) return refused(why);
  alive_ = Clock::now();  // 가던 궤적은 이 걸음이 대신한다
  return Json::object();
}

Json ArmTeleop::plan(const Json& params) {
  const auto& wanted = params["goal"];
  for (const auto& [name, arm] : arms_) {
    if (!arm->plans() || !wanted[arm->joints().front()].is_number()) continue;
    srf_manipulation::PlanGoal goal;
    goal.has_start = true;
    for (const auto& joint : arm->joints()) {
      if (!params["start"][joint].is_number() || !wanted[joint].is_number()) return refused("no value for " + joint);
      goal.start.push_back(params["start"][joint].as_double());
      goal.request.joint_goal.push_back(wanted[joint].as_double());
    }
    goal.request.planner_id = params["planner"].as_string();
    auto plan = arm->plan(goal);
    if (plan.error.empty() && check_ != nullptr) {
      srf_manipulation::Pose now;
      {
        std::lock_guard<std::mutex> lock(mutex_);
        now = now_;
      }
      arm->avoid(plan, *check_, goal, std::move(now));
    }
    if (!plan.error.empty()) return refused(plan.error);
    auto reply = Json::object();
    auto times = Json::array(), points = Json::array();
    for (const auto& point : plan.trajectory.points) times.push(point.time_from_start), points.push(array(point.positions));
    reply["controller"] = name;
    reply["joints"] = array(plan.trajectory.joint_names);
    reply["seconds"] = plan.trajectory.points.back().time_from_start;
    reply["straight"] = plan.straight;
    reply["times"] = times;
    reply["points"] = points;
    std::lock_guard<std::mutex> lock(mutex_);
    arm->keep(++plans_, std::move(plan.trajectory));
    reply["plan"] = plans_;
    return reply;
  }
  return refused("no planner for these joints (tips in configs/arms.yaml)");
}

Json ArmTeleop::execute(const Json& params) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (params["token"].as_int() != token_) return taken();
  const auto why = arms_.at(params["controller"].as_string())->execute(params["plan"].as_int(), token_);
  if (!why.empty()) return refused(why);
  alive_ = Clock::now();
  return Json::object();
}

Json ArmTeleop::alive(const Json& params) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (params["token"].as_int() != token_) return taken();
  alive_ = Clock::now();
  auto reply = Json::object(), running = Json::object(), errors = Json::object();
  for (const auto& [name, arm] : arms_) {
    if (arm->going()) {
      running[name] = true;
    } else if (const auto ended = arm->take_ended()) {
      running[name] = false;
      if (!ended->error.empty()) errors[name] = ended->error;
    }
  }
  reply["running"] = running;
  reply["errors"] = errors;
  return reply;
}

// 궤적은 혼자 끝까지 간다: 화면이 조용하면 세운다
void ArmTeleop::watch() {
  std::lock_guard<std::mutex> lock(mutex_);
  for (const auto& [name, arm] : arms_) arm->watch(token_, Clock::now() - alive_ < kSilent);
}

Json ArmTeleop::torque(const Json& params) {
  using namespace srf_engine::msgs;
  const bool on = params["on"].as_bool();
  std::string why;
  if (!params["joint"].is_string()) {
    why = on ? arms_torque_.activate() : arms_torque_.deactivate();
  } else {
    const auto answer = context_.services().call<SetBoolRequest, SetBoolResponse>(params["joint"].as_string() + "/set_torque", {on});
    if (!answer.success) why = answer.message;
  }
  return why.empty() ? Json::object() : refused(why);
}

Json ArmTeleop::stop() {
  std::lock_guard<std::mutex> lock(mutex_);
  ++token_;
  std::string failed;
  bool reached = false;
  for (const auto& [name, arm] : arms_) {  // 하나가 안 되어도 나머지는 세운다
    for (const auto app : context_.services().owners(arm->goals().client().name() + "/cancel_goal")) {  // 화면이 고른 App (★) 이 다른 것이어도 팔은 선다
      reached = true;
      try {
        arm->goals().client().cancel_all_goals(srf_engine::net::app_id(app));
      } catch (const std::exception& error) {
        failed += name + ": " + error.what() + "  ";
      }
    }
  }
  if (!reached) failed = "no arm that takes commands is connected";
  if (phones_ != nullptr && !context_.services().owners("iphone_imu_arm_teleop/change_state").empty()) failed += phones_->deactivate_everywhere();  // 폰의 걸음은 짧다: 마침 가는 것이 없으면 취소로는 안 선다
  auto reply = Json::object();
  if (!failed.empty()) reply["error"] = failed;
  return reply;
}

}  // namespace openarm
