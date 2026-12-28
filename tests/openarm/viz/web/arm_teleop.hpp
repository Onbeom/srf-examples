#pragma once
// 패널의 슬라이더 → bridge 의 액션 <제어기>/follow_joint_trajectory (front/Arms.ts). 막는 것은 bridge 의 문지기가 한다
//   openarm/start → {token, controllers: {이름: [관절]}}: 움직이는 화면은 하나다. 새로 켠 화면이 가져가고, controllers 가 비면 bridge 가 명령을 안 받는다
//   openarm/move {token, controller, positions, seconds} → {} · {taken: true} · {error}: error 는 앞의 목표가 안 된 까닭
//   openarm/stop: 두 팔을 세우고 아무 화면도 더 못 움직이게 한다
#include <any>
#include <chrono>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "srf_engine/action.hpp"
#include "srf_engine/context.hpp"
#include "srf_engine/msgs/control_msgs.hpp"
#include "srf_viz/web/web_rpc.hpp"

namespace openarm {

class ArmTeleop {
 public:
  // controllers: configs/ros2.yaml 의 것
  ArmTeleop(srf_engine::Context& context, const srf_engine::Json& controllers) : context_(context) {
    for (const auto& [name, joints] : controllers.as_object()) {
      auto& arm = arms_[name];
      for (const auto& joint : joints.as_array()) arm.joints.push_back(joint.as_string());
      arm.client = std::make_unique<Client>(context, name + "/follow_joint_trajectory");
    }
  }

  void add_rpc(srf_viz::web::WebRpc& rpc) {
    using srf_engine::Json;
    using Notify = srf_viz::web::WebRpc::Notify;
    rpc.add("openarm/start", [this](const Json&, const Notify&) { return start(); });
    rpc.add("openarm/move", [this](const Json& params, const Notify&) { return move(params); });
    rpc.add("openarm/stop", [this](const Json&, const Notify&) { return stop(); });
  }

 private:
  using Goal = srf_engine::msgs::control::FollowJointTrajectoryGoal;
  using Result = srf_engine::msgs::control::FollowJointTrajectoryResult;
  using Client = srf_engine::ActionClient<Goal, srf_engine::msgs::control::FollowJointTrajectoryFeedback, Result>;
  static constexpr std::size_t kUnanswered = 3;  // 새 걸음이 앞의 것을 바로 끝낸다. 이만큼 쌓였으면 제어기가 답하지 않는 것이다: 더 보내면 bridge 에 줄을 섰다가 늦게 움직인다
  using Handle = decltype(std::declval<Client>().send_goal(Goal{}));
  struct Arm {
    std::vector<std::string> joints;
    std::unique_ptr<Client> client;
    std::deque<Handle> running;  // 보내고 아직 안 끝난 걸음
  };

  srf_engine::Json start() {
    std::lock_guard<std::mutex> lock(mutex_);
    auto reply = srf_engine::Json::object();
    auto open = srf_engine::Json::object();
    for (auto& [name, arm] : arms_) {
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
    std::erase_if(arm.running, [&reply, &last](const Handle& handle) {
      if (handle->status() == srf_engine::GoalStatus::Accepted) return false;
      if (handle == last && handle->status() == srf_engine::GoalStatus::Aborted) {
        const auto outcome = handle->result(0.0);
        const auto* result = std::any_cast<Result>(&outcome.result);
        reply["error"] = result != nullptr ? result->error_string : std::string("the goal failed");
      }
      return true;
    });
    if (arm.running.size() >= kUnanswered) {
      reply["error"] = "the ROS controller does not answer";
      return reply;
    }
    Goal goal;
    goal.trajectory.joint_names = arm.joints;
    goal.trajectory.points.resize(1);
    for (const auto& position : params["positions"].as_array()) goal.trajectory.points[0].positions.push_back(position.as_double());
    goal.trajectory.points[0].time_from_start = params["seconds"].as_double();
    const auto handle = arm.client->send_goal(goal);
    if (handle->accepted()) arm.running.push_back(handle);
    else reply["error"] = "the bridge did not take the goal";
    return reply;
  }

  srf_engine::Json stop() {
    std::lock_guard<std::mutex> lock(mutex_);
    ++token_;
    std::string failed;
    bool reached = false;
    for (auto& [name, arm] : arms_) {  // 하나가 안 되어도 나머지는 세운다
      try {
        reached = !context_.services().owners(arm.client->name() + "/cancel_goal").empty() || reached;
        arm.client->cancel_all_goals();
      } catch (const std::exception& error) {
        failed += name + ": " + error.what() + "  ";
      }
    }
    if (!reached) failed = "no bridge that takes commands is connected";
    auto reply = srf_engine::Json::object();
    if (!failed.empty()) reply["error"] = failed;
    return reply;
  }

  srf_engine::Context& context_;
  std::mutex mutex_;
  std::map<std::string, Arm> arms_;
  // 때에서 시작한다: 게이트웨이를 다시 켜도 전에 열어 둔 화면의 것과 겹치지 않는다
  std::int64_t token_ = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
};

}  // namespace openarm
