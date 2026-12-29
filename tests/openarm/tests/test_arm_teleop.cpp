// 화면의 팔 명령 (viz/web/arm_teleop.hpp): 팔의 답을 기다리는 동안 관절 값이 와도 답을 읽는다. ./run-tests.sh
#include <chrono>
#include <future>
#include <stdexcept>
#include <string>
#include <thread>

#include "srf_engine/action/action_server.hpp"
#include "srf_engine/context.hpp"
#include "srf_engine/msgs/control_msgs.hpp"
#include "srf_viz/web/web_rpc.hpp"
#include "test_framework.hpp"
#include "viz/web/arm_teleop.hpp"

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

Json call(srf_viz::web::WebRpc& rpc, const std::string& method, const std::string& params) {
  auto answer = std::make_shared<std::promise<std::string>>();
  auto text = answer->get_future();
  rpc.handle(R"({"id":1,"method":")" + method + R"(","params":)" + params + "}", [answer](std::string reply) { answer->set_value(std::move(reply)); });
  if (text.wait_for(20s) != std::future_status::ready) throw std::runtime_error("no answer to " + method);
  return Json::parse(text.get()).value();
}

}  // namespace

SRF_TEST(arm_teleop_refuses_an_app_without_threads) {
  srf_engine::Context viz(app("viz_web", 0));
  bool refused = false;
  try {
    openarm::ArmTeleop teleop(viz, Json::parse(R"({"controllers": {}, "tips": {}})").value(), nullptr);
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
  openarm::ArmTeleop teleop(viz, Json::parse(R"({"controllers": {"left": ["joint"]}, "tips": {}})").value(), nullptr);
  srf_viz::web::WebRpc rpc(viz);
  teleop.add_rpc(rpc);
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
  rpc.shutdown();
}
