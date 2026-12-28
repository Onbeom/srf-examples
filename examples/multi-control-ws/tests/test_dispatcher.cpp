// 배차 · 교통 관제: 로봇의 E-STOP 이 미션을 끝낸다. 풀어도 저절로 다시 가지 않는다. 끊긴 로봇의 주문은 다른 로봇이 한다
#include <atomic>
#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>

#include "nodes/dispatcher/dispatcher_node.hpp"
#include "srf_engine/action.hpp"
#include "srf_engine/context.hpp"
#include "srf_engine/msgs.hpp"
#include "srf_engine/node.hpp"
#include "srf_engine/qos.hpp"
#include "srf_nav/codecs.hpp"
#include "srf_map/codecs.hpp"
#include "srf_map/map_srv.hpp"
#include "srf_nav/msgs.hpp"
#include "test_framework.hpp"

using namespace multi_control;
using namespace std::chrono_literals;
namespace msgs = srf_engine::msgs;

namespace {
srf_engine::Context::Options options(const std::string& name, std::uint16_t port) {
  srf_engine::Context::Options o;
  o.name = o.network.name = name, o.network.host = "127.0.0.1", o.network.port = port, o.network.announce = false, o.network.security = false;
  return o;
}

template <class Done>
bool wait_for(Done done) {
  for (int i = 0; i < 1000; ++i) {
    if (done()) return true;
    std::this_thread::sleep_for(10ms);
  }
  return false;
}

// 지도를 받고, 주행 목표를 끝없이 가고, 누르면 하던 주행이 끝나는 로봇 (opencr-srf EStopNode 가 하는 만큼)
struct Robot {
  srf_engine::Context context;
  srf_engine::Node node;
  std::atomic<bool> on{false}, arrives{false};
  std::atomic<int> goals{0};
  srf_engine::ActionServer<srf_nav::NavigateToPoseGoal, srf_nav::NavigateToPoseFeedback, srf_nav::NavigateToPoseResult> drive;
  Robot(const std::string& name, std::uint16_t port)
      : context(options(name, port)), node(context, "robot"), drive(node, srf_nav::NAVIGATE_TO_POSE_ACTION, [this](auto& handle) -> srf_nav::NavigateToPoseResult {
          ++goals;
          while (!on && !arrives && !handle.is_cancel_requested()) std::this_thread::sleep_for(5ms);
          if (on || handle.is_cancel_requested()) throw std::runtime_error("stopped");  // 돌려주면 도착이 된다
          return {};
        }) {
    node.create_service<srf_map::PutMapFileRequest, srf_map::PutMapFileResponse>("map_catalog/put_map_file", [](const srf_map::PutMapFileRequest&) { return srf_map::PutMapFileResponse{true, ""}; });
    node.create_service<srf_map::LoadMapRequest, srf_map::LoadMapResponse>("map_catalog/load_map", [](const srf_map::LoadMapRequest&) { return srf_map::LoadMapResponse{srf_map::LoadMapResponse::RESULT_SUCCESS}; });
    node.create_timer(0.1, [this] { node.publish("hardware/e_stop", msgs::Bool{on}, srf_engine::QOS_LATCHED); });
  }
};
}  // namespace

SRF_TEST(e_stop_of_one_robot_ends_the_mission_and_the_reset_starts_nothing) {
  srf_nav::register_codecs(), srf_map::register_codecs();
  Robot pak("pak", 9671), pa23("pa23", 9672);
  auto center = options("viz", 9673);
  for (const int port : {9671, 9672}) center.network.add_server("127.0.0.1", static_cast<std::uint16_t>(port));
  srf_engine::Context viz(center);
  const std::string artifacts = MULTI_CONTROL_VIZ_ARTIFACTS;
  auto mission = fleet::Mission::load(artifacts + "/fleet/mission.json");
  for (auto& robot : mission.robots) robot.backlog = 0.0;  // 모두 바로 보낸다
  TrafficSchedulerNode traffic(viz, fleet::Graph::load(artifacts + "/fleet/" + mission.graph));
  DispatcherNode dispatcher(viz, traffic, mission, artifacts);
  const auto started = [&] { return dispatcher.run("keep", 0.0).empty(); };
  const auto press_and_reset = [&] {
    pak.on = true;
    std::this_thread::sleep_for(700ms);
    pak.on = false;
  };
  CHECK(wait_for([&] { return dispatcher.present_mission().robots.size() == 2 && started(); }));
  CHECK(wait_for([&] { return pak.goals > 0 && pa23.goals > 0; }));

  press_and_reset();
  int before = pak.goals;
  const int others = pa23.goals;
  std::this_thread::sleep_for(3s);
  CHECK_EQ(before, pak.goals.load());
  CHECK_EQ(others, pa23.goals.load());  // 미션 전체가 끝난다: 다른 로봇도 선다
  CHECK(dispatcher.status()["run"]["finished"].as_bool());

  CHECK(started());  // 사람이 다시 시작하면 간다
  CHECK(wait_for([&] { return pak.goals > before; }));
  pak.arrives = true;
  CHECK(wait_for([&] { return pak.goals > before + 1; }));  // 출발점을 떠났다
  dispatcher.stop();
  std::this_thread::sleep_for(500ms);
  pak.arrives = false, before = pak.goals;
  CHECK(dispatcher.go_home().empty());
  CHECK(wait_for([&] { return pak.goals > before; }));
  press_and_reset();  // 출발점으로 가던 중
  before = pak.goals;
  std::this_thread::sleep_for(3s);
  CHECK_EQ(before, pak.goals.load());
}

SRF_TEST(a_robot_told_to_stop_while_disconnected_does_not_go_on_when_it_is_back) {
  srf_nav::register_codecs(), srf_map::register_codecs();
  Robot pak("pak", 9674);
  auto center = options("viz", 9675);
  center.network.add_server("127.0.0.1", 9674);
  srf_engine::Context viz(center);
  const std::string fleet_folder = std::string(MULTI_CONTROL_VIZ_ARTIFACTS) + "/fleet/";
  const auto mission = fleet::Mission::load(fleet_folder + "mission.json");
  TrafficSchedulerNode traffic(viz, fleet::Graph::load(fleet_folder + mission.graph));
  traffic.place("pak", mission.robots[0].home);
  CHECK(traffic.assign("pak", mission.robots[0].goal, "order", nullptr));
  CHECK(wait_for([&] { return pak.goals > 0; }));

  const auto cut = [&] {  // 끊긴 동안 하던 주행이 끝났다
    traffic.hold("pak");
    pak.on = true;
    std::this_thread::sleep_for(300ms);
    pak.on = false;
  };
  cut();
  int before = pak.goals;
  CHECK(traffic.resume("pak"));
  CHECK(wait_for([&] { return pak.goals > before; }));  // 연결만 끊겼다 다시 붙었다: 가던 차선의 끝까지 간다

  cut();
  before = pak.goals;
  traffic.halt();  // 끊긴 동안 다른 로봇의 E-STOP
  std::this_thread::sleep_for(500ms);
  CHECK(traffic.resume("pak"));
  std::this_thread::sleep_for(2s);
  CHECK_EQ(before, pak.goals.load());
}

SRF_TEST(the_order_of_a_disconnected_robot_goes_to_another_robot) {
  srf_nav::register_codecs(), srf_map::register_codecs();
  Robot pak("pak", 9676);
  auto pa23 = std::make_unique<Robot>("pa23", 9677);
  auto center = options("viz", 9678);
  for (const int port : {9676, 9677}) center.network.add_server("127.0.0.1", static_cast<std::uint16_t>(port));
  srf_engine::Context viz(center);
  const std::string artifacts = MULTI_CONTROL_VIZ_ARTIFACTS;
  auto mission = fleet::Mission::load(artifacts + "/fleet/mission.json");
  for (auto& robot : mission.robots) robot.backlog = 0.0;
  TrafficSchedulerNode traffic(viz, fleet::Graph::load(artifacts + "/fleet/" + mission.graph));
  DispatcherNode dispatcher(viz, traffic, mission, artifacts);
  CHECK(wait_for([&] { return dispatcher.present_mission().robots.size() == 2 && dispatcher.run("keep", 0.0).empty(); }));
  CHECK(wait_for([&] { return pa23->goals > 0; }));
  pak.arrives = true;
  pa23.reset();
  CHECK(wait_for([&] { return traffic.status()["pa23"]["lost"].as_bool(); }));  // 자리는 막아 둔다
  CHECK(dispatcher.clear_lost("pa23").empty());  // 사람이 치웠다
  CHECK(wait_for([&] { return dispatcher.status()["run"]["finished"].as_bool(); }));  // pak 이 두 주문을 다 했다
}
