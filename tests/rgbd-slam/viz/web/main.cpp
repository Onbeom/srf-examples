// rgbd-slam ws 의 웹 Viz: 지도 · TF · SLAM 패널 (지도 저장 · 모드) · 텔레옵 + 3D 지도 (map_surface) · 카메라 (컬러 영상 · 포인트 클라우드).
//   map_surface 는 3D 탭에 색 점으로 그린다 (srf-map 의 Map 플러그인 — map_surface.js)
#include <cstdio>
#include <string>
#include <utility>

#include "realsense_srf_web_plugin.hpp"
#include "srf_engine/app.hpp"
#include "srf_engine/msgs.hpp"
#include "srf_engine/net/net_protocol.hpp"
#include "srf_engine/qos.hpp"
#include "srf_localization_web_plugins.hpp"
#include "srf_map_web_plugins.hpp"
#include "srf_nav_web_plugins.hpp"
#include "srf_tf_web_plugins.hpp"
#include "srf_viz/web/viz_web.hpp"
#include "srf_viz/web/viz_web_cli.hpp"
#include "srf_viz/web/viz_web_plugins.hpp"

int main(int argc, char** argv) {
  srf_viz::web::VizWebOptions options;
  options.overlay_root = RGBD_SLAM_VIZ_WEB_ROOT;
  bool help = false;
  std::string error;
  if (!srf_viz::web::parse_viz_web_options(argc, argv, options, help, error)) {
    std::fprintf(stderr, "[viz-web] %s\n", error.c_str());
    return 1;
  }
  if (help) return 0;

  srf_viz::web::VizWebPluginRegistry registry;
  srf_map::viz::register_web_plugins(registry, {"map"});
  srf_tf::viz::register_web_plugins(registry, {"tf"});
  srf_localization::viz::register_web_plugins(registry, {"odometry"});
  srf_nav::viz::register_web_plugins(registry, {"slam"});  // SLAM 패널: 모드 (mapping · localization) · 지도 저장 · 불러오기
  srf_viz::web::register_web_plugins(registry, {"teleop_drone", "diagnostics"});
  realsense_srf::viz::register_web_plugin(registry);  // Camera 탭: 컬러 영상 · 지금 보는 포인트 클라우드

  srf_engine::net::PeerNetworkOptions network;
  network.name = "rgbd_slam_viz_web";
  if (!options.robot_host.empty()) network.add_server(options.robot_host, options.robot_port);
  network.token = options.token;
  srf_engine::App app(nullptr, network);
  srf_viz::web::VizWeb web(std::move(options), std::move(registry), app.context());
  if (!web.initialize(error)) {
    std::fprintf(stderr, "[viz-web] %s\n", error.c_str());
    return 1;
  }
  return web.run();
}
