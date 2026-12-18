// multi-control ws 의 웹 Viz: 지도 · TF · 로봇 · odom · SLAM 패널 (지도 저장) · Navigation (목표 찍기 · 경로 · costmap) · 텔레옵 + 3D 지도 (map_surface).
//   map_surface 는 3D 탭에 색 점으로 그린다 (srf-map 의 Map 플러그인 — map_surface.js)
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "lds03_srf_web_plugin.hpp"
#include "opencr_srf_web_plugin.hpp"
#include "opencr_srf/buzzer.hpp"
#include "realsense_srf_web_plugin.hpp"
#include "srf_engine/app.hpp"
#include "srf_engine/msgs.hpp"
#include "srf_engine/net/net_peer.hpp"
#include "srf_engine/net/net_protocol.hpp"
#include "srf_engine/util/json.hpp"
#include "srf_viz/web/web_rpc.hpp"
#include "srf_engine/qos.hpp"
#include "srf_localization_web_plugins.hpp"
#include "srf_map_web_plugins.hpp"
#include "srf_nav_web_plugins.hpp"
#include "srf_tf_web_plugins.hpp"
#include "srf_viz/web/viz_web.hpp"
#include "srf_viz/web/viz_web_cli.hpp"
#include "srf_viz/web/viz_web_plugins.hpp"

// 멀티 로봇 Teleop 탭 (www/plugins/multi_teleop.js): 붙은 로봇을 체크박스로 골라 그 로봇들에게만 주행 명령을 보낸다
class MultiTeleopWebPlugin final : public srf_viz::web::VizWebPlugin {
 public:
  MultiTeleopWebPlugin() : VizWebPlugin({"multi_teleop", "Teleop", "/plugins/multi_teleop.js"}) {}
};

// Robots 탭 (www/plugins/multi_robots.js): 붙은 로봇 · 표시 이름 · 로봇별 2D / 3D 뷰 등록 · 상단 로봇 배지
//   rpc robots/discover: 같은 네트워크에서 알림 (UDP 비콘) 을 보내는 SRF 앱을 찾는다 — 이 viz 에 아직 안 붙은 로봇도 보인다
class MultiRobotsWebPlugin final : public srf_viz::web::VizWebPlugin {
 public:
  MultiRobotsWebPlugin() : VizWebPlugin({"multi_robots", "Robots", "/plugins/multi_robots.js"}) {}
  void configure(srf_viz::web::VizWebHost& host) override {
    host.rpc().add("robots/discover", [](const srf_engine::Json&, const srf_viz::web::WebRpc::Notify&) {
      srf_engine::Json list = srf_engine::Json::array();
      for (const auto& found : srf_engine::net::discover(1.5)) {
        srf_engine::Json entry = srf_engine::Json::object();
        entry["name"] = found.name;
        entry["host"] = found.host;
        entry["port"] = static_cast<double>(found.port);
        entry["auth"] = found.auth;
        list.push(std::move(entry));
      }
      return list;
    });
  }
};

int main(int argc, char** argv) {
  // --drone: 바퀴 로봇용 teleop 대신 드론용 teleop_drone (옆 · 위아래) 을 붙인다. 나머지 인자는 srf-viz 가 읽는다
  bool drone = false;
  std::vector<char*> rest{argv[0]};
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) == "--drone") drone = true;
    else rest.push_back(argv[i]);
  }
  argc = static_cast<int>(rest.size());
  argv = rest.data();
  bool robot_given = false;  // 서버 모드: --robot 이 없으면 아무 로봇에도 먼저 붙지 않는다 (로봇이 이 PC 의 --peer-port 로 붙어 온다)
  for (int i = 1; i < argc; ++i) robot_given = robot_given || std::string(argv[i]) == "--robot";
  srf_viz::web::VizWebOptions options;
  options.overlay_root = MULTI_CONTROL_VIZ_WEB_ROOT;
  bool help = false;
  std::string error;
  if (!srf_viz::web::parse_viz_web_options(argc, argv, options, help, error)) {
    std::fprintf(stderr, "[viz-web] %s\n", error.c_str());
    return 1;
  }
  if (help) return 0;
  if (!robot_given) options.robot_host.clear();
  options.builtin_views.clear();  // 코어의 2D · 3D 는 로봇 한 대용 — 이 ws 는 뷰를 플러그인으로 직접 등록한다

  // 멀티 로봇: Robots 탭에서 로봇별 2D / 3D 뷰를 등록하면 코어가 그 로봇을 "보는 로봇" 으로 삼는다 — 아래 지도 · TF · odom · SLAM · Navigation
  //   플러그인은 보는 로봇의 데이터만 받고, 보내는 명령 (지도 불러오기 · Initialpose · 목표) 도 그 로봇에게만 간다 (app.js setFocusRobot).
  //   Teleop · Diagnostics · Apps 는 모든 로봇을 함께 본다. 장치 패널 (OpenCR · LDS-03 · RealSense · Camera) 은 패널 위 "로봇" 에서 고른 로봇 것.
  srf_viz::web::VizWebPluginRegistry registry;
  registry.add("multi_robots", [] { return std::make_unique<MultiRobotsWebPlugin>(); });  // 처음 탭: 로봇 목록 · 로봇별 뷰 등록
  srf_map::viz::register_web_plugins(registry, {"map"});
  srf_tf::viz::register_web_plugins(registry, {"tf"});
  srf_localization::viz::register_web_plugins(registry, {"odometry"});
  srf_nav::viz::register_web_plugins(registry, {"slam", "navigation"});
  srf_viz::web::register_web_plugins(registry, {"diagnostics", "apps"});  // apps: 붙은 로봇 목록 (srf/apps) — Robots · Teleop 탭도 이걸 읽는다
  registry.add("multi_teleop", [] { return std::make_unique<MultiTeleopWebPlugin>(); });
  opencr_srf::viz::register_web_plugin(registry);
  lds03_srf::viz::register_web_plugin(registry);
  realsense_srf::viz::register_web_plugin(registry);
  options.forward_topics = {{"map_name", srf_engine::net::Kind::String, srf_engine::QOS_LATCHED}};  // SLAM 패널이 보는 지금 지도 이름

  srf_engine::net::PeerNetworkOptions network;
  network.name = "multi_control_viz_web";
  if (!options.robot_host.empty()) network.add_server(options.robot_host, options.robot_port);
  network.token = options.token;
  if (options.peer_port != 0) {  // 로봇이 붙어 오는 자리 (같은 토큰). 앱 이름은 로봇이 호스트명으로 밝힌다
    network.host = "0.0.0.0";
    network.port = options.peer_port;
    network.announce = false;
    network.relay = false;  // viz 는 가운데 허브지만 로봇끼리 토픽을 넘기지 않는다 (한 로봇의 cmd_vel 이 다른 로봇을 몰았다)
  }
  srf_engine::App app(nullptr, network);
  opencr_srf::register_buzzer_codecs();
  srf_viz::web::VizWeb web(std::move(options), std::move(registry), app.context());
  // OpenCR 패널의 Beep: 보는 로봇의 buzzer 서비스 (rpc "app" → 그 로봇에게만, web_rpc)
  web.rpc().add("buzzer", [&context = app.context()](const srf_engine::Json& params, const srf_viz::web::WebRpc::Notify&) {
    opencr_srf::BuzzerRequest request;
    request.frequency = static_cast<std::int32_t>(params["frequency"].as_int(2000));
    request.duration = static_cast<std::int32_t>(params["duration"].as_int(150));
    const auto response = context.services().call<opencr_srf::BuzzerRequest, opencr_srf::BuzzerResponse>("buzzer", request);
    srf_engine::Json result = srf_engine::Json::object();
    result["success"] = response.success;
    result["message"] = response.message;
    return result;
  });
  if (!web.initialize(error)) {
    std::fprintf(stderr, "[viz-web] %s\n", error.c_str());
    return 1;
  }
  return web.run();
}
