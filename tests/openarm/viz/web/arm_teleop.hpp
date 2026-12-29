#pragma once
// 패널의 슬라이더 → 팔 (robot · simulator) 의 액션 <제어기>/follow_joint_trajectory (front/Arms.ts). 막는 것은 팔 쪽이 한다 (engine/robot)
//   openarm/start → {token, controllers: {이름: [관절]}}: 움직이는 화면은 하나다. 새로 켠 화면이 가져가고, controllers 가 비면 팔이 명령을 안 받는다 (안 붙었거나 --read-only)
//   openarm/move {token, controller, positions, seconds} → {} · {taken: true} · {error}: error 는 앞의 걸음이 안 된 까닭 (거절 · E-STOP · 다른 App 이 팔을 가져갔다). 그러면 이 걸음은 안 보내고 화면도 그만 간다: E-STOP 을 푼 팔이 저절로 움직이면 안 된다
//   openarm/plan {start, goal: {관절: 값}, planner} → {plan, controller, joints, seconds, straight, times, points} · {error}: 팔마다 하나 있는 srf-manipulation 의 계획 노드가 세우고, 다른 팔이나 제 몸에 닿는 길이면 거절한다. 아무것도 안 움직인다
//   openarm/execute {token, controller, plan} → {} · {taken} · {error}: 보여 준 그 궤적을 보낸다
//   openarm/alive {token} → {running: {제어기: 가는 중}, errors} · {taken}: 궤적이 가는 동안 화면이 자꾸 부른다. kSilent 동안 안 오면 그 궤적을 취소한다 (화면이 죽었다)
//   openarm/stop: 두 팔을 세우고 아무 화면도 더 못 움직이게 한다
#include <any>
#include <chrono>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "engine/arm_check.hpp"
#include "srf_engine/action/action_client.hpp"
#include "srf_engine/context.hpp"
#include "srf_engine/msgs/control_msgs.hpp"
#include "srf_engine/node.hpp"
#include "srf_manipulation/msgs.hpp"
#include "srf_manipulation/nodes/moveit_planner_node.hpp"
#include "srf_viz/web/web_rpc.hpp"

namespace openarm {

class ArmTeleop {
 public:
  // 팔이 둘이면 계획 노드도 둘이다: 이름을 갈라 준다 (Context::Options::remappings)
  static std::vector<srf_engine::Remapping> remappings(const srf_engine::Json& arms) {
    std::vector<srf_engine::Remapping> out;
    for (const auto& [name, tip] : arms["tips"].as_object()) {
      for (const std::string from : {srf_manipulation::PLAN_ACTION, "moveit/planner_list", srf_manipulation::PLANNER_QUERY_SERVICE}) out.push_back({from, name + "/" + from, planner_name(name)});
    }
    return out;
  }

  // arms: configs/arms.yaml. check: 없으면 (화면 쪽에 로봇의 파일이 없으면) 충돌은 팔이 있는 쪽만 본다
  ArmTeleop(srf_engine::Context& context, const srf_engine::Json& arms, const ArmCheck* check) : context_(context), node_(context, "openarm_teleop"), check_(check) {
    // 스레드가 없으면 콜백이 연결을 읽는 스레드에서 돈다: mutex_ 를 쥔 move 는 답을, 그 스레드는 mutex_ 를 기다려 연결이 끊기고 멈추기도 그동안 안 된다
    if (context.executor().inline_mode()) throw std::invalid_argument("ArmTeleop needs an App with executor_threads > 0");
    node_.subscribe<srf_engine::msgs::JointState>("joint_states", [this](const srf_engine::msgs::JointState& state) {
      std::lock_guard<std::mutex> lock(mutex_);
      for (std::size_t i = 0; i < state.name.size() && i < state.position.size(); ++i) now_[state.name[i]] = state.position[i];
    });
    for (const auto& [name, joints] : arms["controllers"].as_object()) {
      auto& arm = arms_[name];
      for (const auto& joint : joints.as_array()) arm.joints.push_back(joint.as_string());
      arm.client = std::make_unique<Client>(context, name + "/follow_joint_trajectory");
      if (!arms["tips"][name].is_string()) continue;  // 그리퍼
      arm.planner = std::make_unique<srf_manipulation::MoveItPlannerNode>(context, planner_name(name), std::map<std::string, srf_engine::ParamValue>{
          {"base_link", arms["root_frame"].as_string()}, {"tip_link", arms["tips"][name].as_string()}, {"joint_names", arm.joints}, {"gripper_joint", std::string()},
          {"max_joint_speed", 0.5}, {"cartesian_speed", 0.1}});  // 슬라이더와 같은 빠르기, 팔 쪽 한계의 반
      arm.plans = std::make_unique<Planning>(context, name + "/" + srf_manipulation::PLAN_ACTION);
    }
    node_.create_wall_timer(0.1, [this] { watch(); });
  }

  ~ArmTeleop() { node_.shutdown(); }  // watch() 가 팔을 만지기 전에

  void add_rpc(srf_viz::web::WebRpc& rpc) {
    using srf_engine::Json;
    using Notify = srf_viz::web::WebRpc::Notify;
    rpc.add("openarm/start", [this](const Json&, const Notify&) { return start(); });
    rpc.add("openarm/move", [this](const Json& params, const Notify&) { return move(params); });
    rpc.add("openarm/plan", [this](const Json& params, const Notify&) { return plan(params); }, true);  // 몇 초 걸릴 수 있다: 멈추기가 기다리지 않게
    rpc.add("openarm/execute", [this](const Json& params, const Notify&) { return execute(params); });
    rpc.add("openarm/alive", [this](const Json& params, const Notify&) { return alive(params); });
    rpc.add("openarm/stop", [this](const Json&, const Notify&) { return stop(); });
  }

 private:
  using Goal = srf_engine::msgs::control::FollowJointTrajectoryGoal;
  using Result = srf_engine::msgs::control::FollowJointTrajectoryResult;
  using Client = srf_engine::ActionClient<Goal, srf_engine::msgs::control::FollowJointTrajectoryFeedback, Result>;
  using Planning = srf_engine::ActionClient<srf_manipulation::PlanGoal, srf_manipulation::PlanFeedback, srf_manipulation::PlanResult>;
  using Clock = std::chrono::steady_clock;
  static constexpr std::chrono::milliseconds kSilent{500};
  static constexpr std::size_t kUnanswered = 3;  // 새 걸음이 앞의 것을 바로 끝낸다. 이만큼 쌓였으면 제어기가 답하지 않는 것이다: 더 보내면 줄을 섰다가 늦게 움직인다
  using Handle = decltype(std::declval<Client>().send_goal(Goal{}));
  struct Arm {
    std::vector<std::string> joints;
    std::unique_ptr<Client> client;
    std::deque<Handle> running;  // 보내고 아직 안 끝난 걸음
    std::unique_ptr<srf_manipulation::MoveItPlannerNode> planner;  // 없으면 계획하지 않는다
    std::unique_ptr<Planning> plans;
    std::int64_t plan = 0;  // 화면이 보고 있는 계획의 번호, 0 = 없다
    srf_engine::msgs::control::JointTrajectory trajectory;
    Handle run;  // 가는 중인 궤적
    std::int64_t run_token = 0;
  };

  static std::string planner_name(const std::string& controller) { return controller + "_planner"; }
  static srf_engine::Json refused(const std::string& why) {
    auto reply = srf_engine::Json::object();
    reply["error"] = why;
    return reply;
  }

  static std::string why_ended(Handle::element_type& handle) {
    const auto outcome = handle.result(0.0);
    const auto* result = std::any_cast<Result>(&outcome.result);
    if (result != nullptr && !result->error_string.empty()) return result->error_string;
    return handle.status() == srf_engine::GoalStatus::Canceled ? "canceled" : "the goal failed";
  }

  srf_engine::Json plan(const srf_engine::Json& params) {
    const auto& wanted = params["goal"];
    for (auto& [name, arm] : arms_) {
      if (!arm.planner || !wanted[arm.joints.front()].is_number()) continue;
      srf_manipulation::PlanGoal goal;
      goal.has_start = true;
      for (const auto& joint : arm.joints) {
        if (!params["start"][joint].is_number() || !wanted[joint].is_number()) return refused("no value for " + joint);
        goal.start.push_back(params["start"][joint].as_double());
        goal.request.joint_goal.push_back(wanted[joint].as_double());
      }
      goal.request.planner_id = params["planner"].as_string();
      const auto handle = arm.plans->send_goal(goal, {}, srf_engine::net::app_id(context_.id()));  // 이 App 안의 노드에게: rpc 의 대상은 팔이다
      const auto outcome = handle->result(10.0);
      const auto* planned = std::any_cast<srf_manipulation::PlanResult>(&outcome.result);
      if (planned == nullptr) return refused("the planner did not answer");
      if (planned->error_code != srf_manipulation::PlanResult::NONE) return refused(planned->error_msg);
      auto reply = srf_engine::Json::object();
      auto names = srf_engine::Json::array(), times = srf_engine::Json::array(), points = srf_engine::Json::array();
      for (const auto& joint : planned->trajectory.joint_names) names.push(joint);
      for (const auto& point : planned->trajectory.points) {
        times.push(point.time_from_start);
        auto positions = srf_engine::Json::array();
        for (const double position : point.positions) positions.push(position);
        points.push(positions);
      }
      if (check_ != nullptr) {
        srf_manipulation::Pose now;
        {
          std::lock_guard<std::mutex> lock(mutex_);
          now = now_;
        }
        for (std::size_t i = 0; i < arm.joints.size(); ++i) now[arm.joints[i]] = goal.start[i];
        std::vector<std::vector<double>> way;
        for (const auto& point : planned->trajectory.points) way.push_back(point.positions);
        if (const auto why = check_->path(planned->trajectory.joint_names, way, now); !why.empty()) return refused(why);
      }
      std::lock_guard<std::mutex> lock(mutex_);
      arm.plan = ++plans_;
      arm.trajectory = planned->trajectory;
      arm.trajectory.header = {};  // 0 = 받는 대로 시작
      reply["plan"] = arm.plan;
      reply["controller"] = name;
      reply["joints"] = names;
      reply["seconds"] = planned->trajectory.points.back().time_from_start;
      reply["straight"] = planned->cartesian;
      reply["times"] = times;
      reply["points"] = points;
      return reply;
    }
    return refused("no planner for these joints (tips in configs/arms.yaml)");
  }

  srf_engine::Json execute(const srf_engine::Json& params) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto reply = srf_engine::Json::object();
    if (params["token"].as_int() != token_) {
      reply["taken"] = true;
      return reply;
    }
    auto& arm = arms_.at(params["controller"].as_string());
    if (arm.plan == 0 || params["plan"].as_int() != arm.plan) return refused("this plan is gone, plan again");
    if (arm.run && arm.run->status() == srf_engine::GoalStatus::Accepted) return refused("the arm is still going");
    arm.plan = 0;
    Goal goal;
    goal.trajectory = std::move(arm.trajectory);
    Handle handle;
    try {
      handle = arm.client->send_goal(goal);
    } catch (...) {  // 답이 늦었을 뿐 이미 받았을 수 있다. 핸들이 없으면 watch() 가 못 세운다
      try {
        arm.client->cancel_all_goals();
      } catch (const std::exception&) {
      }
      throw;
    }
    if (!handle->accepted()) return refused("the arm did not take the goal");
    arm.running.push_back(handle);
    arm.run = handle;
    arm.run_token = token_;
    alive_ = Clock::now();
    return reply;
  }

  srf_engine::Json alive(const srf_engine::Json& params) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto reply = srf_engine::Json::object();
    if (params["token"].as_int() != token_) {
      reply["taken"] = true;
      return reply;
    }
    alive_ = Clock::now();
    auto running = srf_engine::Json::object(), errors = srf_engine::Json::object();
    for (auto& [name, arm] : arms_) {
      if (!arm.run) continue;
      const auto status = arm.run->status();
      running[name] = status == srf_engine::GoalStatus::Accepted;
      if (status == srf_engine::GoalStatus::Accepted) continue;
      if (status != srf_engine::GoalStatus::Succeeded) {
        errors[name] = why_ended(*arm.run);
      }
      std::erase(arm.running, arm.run);
      arm.run.reset();
    }
    reply["running"] = running;
    reply["errors"] = errors;
    return reply;
  }

  // 궤적은 혼자 끝까지 간다: 보던 화면이 죽었거나 팔을 넘겨줬으면 세운다. 취소가 안 닿았으면 다음 번에 다시
  void watch() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& [name, arm] : arms_) {
      if (!arm.run || (arm.run_token == token_ && Clock::now() - alive_ < kSilent)) continue;
      if (arm.run->status() != srf_engine::GoalStatus::Accepted) {
        std::erase(arm.running, arm.run);
        arm.run.reset();
        continue;
      }
      try {
        arm.run->cancel();
      } catch (const std::exception&) {  // 하나가 안 되어도 나머지는 세운다
      }
    }
  }

  srf_engine::Json start() {
    std::lock_guard<std::mutex> lock(mutex_);
    auto reply = srf_engine::Json::object();
    auto open = srf_engine::Json::object();
    for (auto& [name, arm] : arms_) {
      arm.running.clear();  // 앞 화면의 걸음이 어떻게 끝났는지는 이 화면의 일이 아니다
      if (context_.services().owners(arm.client->name() + "/send_goal").empty()) continue;
      auto joints = srf_engine::Json::array();
      for (const auto& joint : arm.joints) joints.push(joint);
      open[name] = joints;
    }
    reply["token"] = ++token_;
    reply["controllers"] = open;
    return reply;
  }

  srf_engine::Json move(const srf_engine::Json& params) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto reply = srf_engine::Json::object();
    if (params["token"].as_int() != token_) {
      reply["taken"] = true;
      return reply;
    }
    auto& arm = arms_.at(params["controller"].as_string());
    const auto last = arm.running.empty() ? Handle{} : arm.running.back();  // 앞의 것들은 뒤의 것이 대신해서 끝난 것이다
    std::string why;
    std::erase_if(arm.running, [&why, &last](const Handle& handle) {
      if (handle->status() == srf_engine::GoalStatus::Accepted) return false;
      if (handle == last && handle->status() != srf_engine::GoalStatus::Succeeded) why = why_ended(*handle);
      return true;
    });
    if (!why.empty()) return refused(why);
    if (arm.running.size() >= kUnanswered) {
      reply["error"] = "the controller of the arm does not answer";
      return reply;
    }
    Goal goal;
    goal.trajectory.joint_names = arm.joints;
    goal.trajectory.points.resize(1);
    for (const auto& position : params["positions"].as_array()) goal.trajectory.points[0].positions.push_back(position.as_double());
    goal.trajectory.points[0].time_from_start = params["seconds"].as_double();
    const auto handle = arm.client->send_goal(goal);
    alive_ = Clock::now();  // 가던 궤적은 이 걸음이 대신한다. 걸음이 거절되면 팔은 선다
    if (handle->accepted()) arm.running.push_back(handle);
    else reply["error"] = "the arm did not take the goal";
    return reply;
  }

  srf_engine::Json stop() {
    std::lock_guard<std::mutex> lock(mutex_);
    ++token_;
    std::string failed;
    bool reached = false;
    for (auto& [name, arm] : arms_) {  // 하나가 안 되어도 나머지는 세운다
      for (const auto app : context_.services().owners(arm.client->name() + "/cancel_goal")) {  // 화면이 고른 App (★) 이 다른 것이어도 팔은 선다
        reached = true;
        try {
          arm.client->cancel_all_goals(srf_engine::net::app_id(app));
        } catch (const std::exception& error) {
          failed += name + ": " + error.what() + "  ";
        }
      }
    }
    if (!reached) failed = "no arm that takes commands is connected";
    auto reply = srf_engine::Json::object();
    if (!failed.empty()) reply["error"] = failed;
    return reply;
  }

  srf_engine::Context& context_;
  srf_engine::Node node_;
  const ArmCheck* const check_;
  srf_manipulation::Pose now_;  // 관절 → 마지막 joint_states (mutex_)
  Clock::time_point alive_{};
  std::int64_t plans_ = 0;
  std::mutex mutex_;
  std::map<std::string, Arm> arms_;
  // 때에서 시작한다: 게이트웨이를 다시 켜도 전에 열어 둔 화면의 것과 겹치지 않는다
  std::int64_t token_ = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
};

}  // namespace openarm
