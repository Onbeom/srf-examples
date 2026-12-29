#include "viz/core/arm_teleop.hpp"

#include <exception>
#include <stdexcept>
#include <utility>

namespace openarm {
namespace {

constexpr std::chrono::milliseconds kSilent{500};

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

ArmTeleop::Drive ArmTeleop::start() {
  std::lock_guard<std::mutex> lock(mutex_);
  Drive drive{.token = ++token_, .controllers = {}};
  for (const auto& [name, arm] : arms_) {
    arm->goals().forget();  // 앞 화면의 걸음이 어떻게 끝났는지는 이 화면의 일이 아니다
    if (arm->goals().has_arm()) drive.controllers[name] = arm->joints();
  }
  return drive;
}

ArmTeleop::Answer ArmTeleop::move(std::int64_t token, const std::string& controller, std::vector<double> positions, double seconds) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (token != token_) return {.taken = true, .error = {}};
  auto& goals = arms_.at(controller)->goals();
  auto why = goals.refused();
  if (why.empty()) why = goals.step(std::move(positions), seconds);
  if (why.empty()) alive_ = Clock::now();  // 가던 궤적은 이 걸음이 대신한다
  return {.taken = false, .error = why};
}

ArmTeleop::Proposal ArmTeleop::plan(const srf_manipulation::Pose& start, const srf_manipulation::Pose& wanted, const std::string& planner) {
  for (const auto& [name, arm] : arms_) {
    if (!arm->plans() || !wanted.contains(arm->joints().front())) continue;
    Proposal out{.id = 0, .controller = name, .error = {}, .straight = false, .trajectory = {}};
    srf_manipulation::PlanGoal goal;
    goal.has_start = true;
    for (const auto& joint : arm->joints()) {
      if (!start.contains(joint) || !wanted.contains(joint)) return out.error = "no value for " + joint, out;
      goal.start.push_back(start.at(joint));
      goal.request.joint_goal.push_back(wanted.at(joint));
    }
    goal.request.planner_id = planner;
    auto plan = arm->plan(goal);
    if (plan.error.empty() && check_ != nullptr) {
      srf_manipulation::Pose now;
      {
        std::lock_guard<std::mutex> lock(mutex_);
        now = now_;
      }
      arm->avoid(plan, *check_, goal, std::move(now));
    }
    if (!plan.error.empty()) return out.error = plan.error, out;
    out.straight = plan.straight;
    out.trajectory = plan.trajectory;
    std::lock_guard<std::mutex> lock(mutex_);
    arm->keep(out.id = ++plans_, std::move(plan.trajectory));
    return out;
  }
  return {.id = 0, .controller = {}, .error = "no planner for these joints (tips in configs/arms.yaml)", .straight = false, .trajectory = {}};
}

ArmTeleop::Answer ArmTeleop::execute(std::int64_t token, const std::string& controller, std::int64_t plan) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (token != token_) return {.taken = true, .error = {}};
  const auto why = arms_.at(controller)->execute(plan, token_);
  if (why.empty()) alive_ = Clock::now();
  return {.taken = false, .error = why};
}

ArmTeleop::Progress ArmTeleop::alive(std::int64_t token) {
  std::lock_guard<std::mutex> lock(mutex_);
  Progress progress;
  if (token != token_) return progress.taken = true, progress;
  alive_ = Clock::now();
  for (const auto& [name, arm] : arms_) {
    if (arm->going()) {
      progress.running[name] = true;
    } else if (const auto ended = arm->take_ended()) {
      progress.running[name] = false;
      if (!ended->error.empty()) progress.errors[name] = ended->error;
    }
  }
  return progress;
}

// 궤적은 혼자 끝까지 간다: 화면이 조용하면 세운다
void ArmTeleop::watch() {
  std::lock_guard<std::mutex> lock(mutex_);
  for (const auto& [name, arm] : arms_) arm->watch(token_, Clock::now() - alive_ < kSilent);
}

std::string ArmTeleop::torque(bool on, const std::string& joint) {
  using namespace srf_engine::msgs;
  if (joint.empty()) return on ? arms_torque_.activate() : arms_torque_.deactivate();
  const auto answer = context_.services().call<SetBoolRequest, SetBoolResponse>(joint + "/set_torque", {on});
  return answer.success ? std::string() : answer.message;
}

std::string ArmTeleop::stop() {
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
  return failed;
}

}  // namespace openarm
