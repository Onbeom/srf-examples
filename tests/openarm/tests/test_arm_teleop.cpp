// 화면의 팔 명령 (viz/core/arm_teleop.hpp): 팔의 답을 기다리는 동안 관절 값이 와도 답을 읽는다. ./run-tests.sh
#include <atomic>
#include <chrono>
#include <future>
#include <stdexcept>
#include <string>
#include <thread>

#include "srf_engine/action/action_client.hpp"
#include "srf_engine/action/action_server.hpp"
#include "srf_engine/context.hpp"
#include "srf_engine/msgs/control_msgs.hpp"
#include "srf_viz/web/web_rpc.hpp"
#include "test_framework.hpp"
#include "viz/core/arm_teleop.hpp"
#include "viz/web/arm_teleop_rpc.hpp"

namespace {

using srf_engine::Json;
using namespace std::chrono_literals;
namespace control = srf_engine::msgs::control;

srf_engine::Context::Options app(const std::string& name, std::size_t threads) {
  srf_engine::Context::Options options;
  options.name = name;
  options.executor_threads = threads;
  options.network.security = false;
  options.network.host = "127.0.0.1";
  options.network.port = 0;
  options.network.announce = false;
  options.network.trust_known_apps = true;
  return options;
}

Json call(srf_viz::web::WebRpc& rpc, const std::string& method, const std::string& params, const std::string& to = "") {
  auto answer = std::make_shared<std::promise<std::string>>();
  auto text = answer->get_future();
  rpc.handle(R"({"id":1,"method":")" + method + R"(","app":")" + to + R"(","params":)" + params + "}", [answer](std::string reply) { answer->set_value(std::move(reply)); });
  if (text.wait_for(20s) != std::future_status::ready) throw std::runtime_error("no answer to " + method);
  return Json::parse(text.get()).value();
}

}  // namespace

SRF_TEST(arm_teleop_refuses_an_app_without_threads) {
  srf_engine::Context viz(app("viz_web", 0));
  bool refused = false;
  try {
    openarm::ArmTeleop teleop(viz, openarm::ArmsConfig(), nullptr);
  } catch (const std::invalid_argument&) {
    refused = true;
  }
  CHECK(refused);
}

SRF_TEST(arm_teleop_reads_the_answer_of_the_arm_while_joint_states_come) {
  srf_engine::Context arm(app("arm", 0));
  srf_engine::ActionServer<control::FollowJointTrajectoryGoal, control::FollowJointTrajectoryFeedback, control::FollowJointTrajectoryResult> controller(
      arm, "left/follow_joint_trajectory", [](auto&) { return control::FollowJointTrajectoryResult{}; },
      [&arm](const control::FollowJointTrajectoryGoal&) {  // 관절 값이 답보다 먼저 간다
        srf_engine::msgs::JointState state;
        state.name = {"joint"}, state.position = {0.0};
        arm.topics().publish("joint_states", state);
        std::this_thread::sleep_for(200ms);
        return true;
      });

  auto options = app("viz_web", 2);
  options.network.add_server("127.0.0.1", arm.peer_network()->port());
  srf_engine::Context viz(options);
  openarm::ArmTeleop teleop(viz, openarm::ArmsConfig(Json::parse(R"({"controllers": {"left": ["joint"]}})").value()), nullptr);
  srf_viz::web::WebRpc rpc(viz);
  openarm::ArmTeleopRpc teleop_rpc(teleop);
  teleop_rpc.add_to(rpc);
  rpc.start();
  for (int i = 0; i < 500 && viz.services().owners("left/follow_joint_trajectory/send_goal").empty(); ++i) std::this_thread::sleep_for(10ms);
  std::this_thread::sleep_for(500ms);  // 팔이 이 App 의 구독을 알 때까지

  const auto token = call(rpc, "openarm/start", "{}")["result"]["token"].as_int();
  const auto asked = std::chrono::steady_clock::now();
  const auto reply = call(rpc, "openarm/move", R"({"token":)" + std::to_string(token) + R"(,"controller":"left","positions":[0.1],"seconds":0.5})");
  const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - asked).count();
  std::printf("  answered in %.2f s: %s\n", seconds, reply.dump().c_str());
  CHECK(!reply.contains("error") && !reply["result"].contains("error"));
  CHECK(seconds < 1.0);
  const auto unknown = call(rpc, "openarm/move", R"({"token":)" + std::to_string(token) + R"(,"controller":"left","positions":[null],"seconds":0.5})");  // 자리를 모르는 관절을 0 으로 보내지 않는다
  CHECK(unknown["result"].contains("error"));
  rpc.shutdown();
}

// 화면의 rpc 는 고른 App (★) 에게 간다. 다른 App (아이폰) 을 고른 채 눌러도 팔은 서야 한다
SRF_TEST(arm_teleop_stops_the_arm_while_the_page_shows_another_app) {
  srf_engine::Context arm(app("arm", 2)), phones(app("phones", 0));
  std::atomic<bool> stopped{false};
  srf_engine::ActionServer<control::FollowJointTrajectoryGoal, control::FollowJointTrajectoryFeedback, control::FollowJointTrajectoryResult> controller(
      arm, "left/follow_joint_trajectory", [&stopped](auto& goal) {
        for (int i = 0; i < 1000 && !goal.is_cancel_requested(); ++i) std::this_thread::sleep_for(10ms);
        stopped = goal.is_cancel_requested();
        return control::FollowJointTrajectoryResult{};
      }, [](const control::FollowJointTrajectoryGoal&) { return true; });

  auto options = app("viz_web", 2);
  options.network.add_server("127.0.0.1", arm.peer_network()->port());
  options.network.add_server("127.0.0.1", phones.peer_network()->port());
  srf_engine::Context viz(options);
  openarm::ArmTeleop teleop(viz, openarm::ArmsConfig(Json::parse(R"({"controllers": {"left": ["joint"]}})").value()), nullptr);
  srf_viz::web::WebRpc rpc(viz);
  openarm::ArmTeleopRpc teleop_rpc(teleop);
  teleop_rpc.add_to(rpc);
  rpc.start();
  for (int i = 0; i < 500 && viz.services().owners("left/follow_joint_trajectory/cancel_goal").empty(); ++i) std::this_thread::sleep_for(10ms);

  // 다른 쪽 (run-move.sh) 이 보낸 목표
  srf_engine::ActionClient<control::FollowJointTrajectoryGoal, control::FollowJointTrajectoryFeedback, control::FollowJointTrajectoryResult> mover(arm, "left/follow_joint_trajectory");
  CHECK(mover.send_goal(control::FollowJointTrajectoryGoal{})->accepted());
  const auto reply = call(rpc, "openarm/stop", "{}", "phones");
  CHECK(!reply.contains("error") && !reply["result"].contains("error"));
  for (int i = 0; i < 200 && !stopped; ++i) std::this_thread::sleep_for(10ms);
  CHECK(stopped);
  rpc.shutdown();
}
