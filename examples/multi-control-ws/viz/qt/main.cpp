// multi-control ws 의 Qt Viz: srf-viz Qt 뷰어 + 라이브러리 패널 (지도 · 주행 · TF · odom · 장치 · 자원).
//   로봇 여러 대: --robot HOST:PORT 를 여러 번 주면 그 로봇들에 같이 붙는다 (또는 --peer-port 로 로봇이 붙어 온다). 나머지 인자는 srf-viz 가 읽는다
#include <QApplication>

#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "lds03_srf_qt_plugin.hpp"
#include "opencr_srf_qt_plugin.hpp"
#include "realsense_srf_qt_plugin.hpp"
#include "srf_engine/app.hpp"
#include "srf_localization_qt_plugins.hpp"
#include "srf_map_qt_plugins.hpp"
#include "srf_nav_qt_plugins.hpp"
#include "srf_system_agent_qt_plugins.hpp"
#include "srf_tf_qt_plugins.hpp"
#include "srf_viz/qt/plugins/registry.hpp"
#include "srf_viz/qt/viz.hpp"
#include "srf_viz/qt/viz_cli.hpp"

int main(int argc, char** argv) {
  QApplication application(argc, argv);

  std::vector<std::string> robots;
  std::vector<char*> rest{argv[0]};
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) == "--robot" && i + 1 < argc) robots.emplace_back(argv[++i]);
    else rest.push_back(argv[i]);
  }
  argc = static_cast<int>(rest.size());
  argv = rest.data();

  srf_viz::qt::VizCliDefaults defaults;
  defaults.fixed_frame = "map";
  defaults.tab = "map";
  defaults.plugins = "slam,navigation,mapeditor,markers,map_surface,tf,odometry,teleop,opencr,lds03,realsense,diagnostics,apps,resources";
  defaults.usage_extra = "[--robot HOST:PORT]...  (여러 번 = 로봇 여러 대)";

  srf_viz::qt::VizOptions options;
  bool help = false;
  std::string error;
  if (!srf_viz::qt::parse_viz_options(argc, argv, defaults, options, help, error)) {
    std::fprintf(stderr, "[viz-qt] %s\n", error.c_str());
    return 1;
  }
  if (help) return 0;

  srf_viz::qt::VizPluginRegistry registry;
  srf_viz::qt::register_qt_plugins(registry, options.plugins);
  srf_system_agent::viz::register_qt_plugins(registry, options.plugins);
  srf_nav::viz::register_qt_plugins(registry, options.plugins);
  srf_map::viz::register_qt_plugins(registry, options.plugins);
  srf_tf::viz::register_qt_plugins(registry, options.plugins);
  srf_localization::viz::register_qt_plugins(registry, options.plugins);
  opencr_srf::viz::register_qt_plugin(registry);
  lds03_srf::viz::register_qt_plugin(registry);
  realsense_srf::viz::register_qt_plugin(registry);

  auto network = srf_viz::qt::peer_network_options(options);
  network.name = "viz_qt";
  network.relay = false;  // 로봇끼리 토픽을 넘기지 않는다 (viz-web 과 같다 — 한 로봇의 cmd_vel 이 다른 로봇을 몰았다)
  for (const auto& robot : robots) network.servers.push_back(robot.find(':') == std::string::npos ? robot + ":9000" : robot);
  srf_engine::App app(nullptr, network);
  srf_viz::qt::Viz viz(app.context(), std::move(options), std::move(registry));
  if (!viz.initialize(error)) {
    std::fprintf(stderr, "[viz-qt] %s\n", error.c_str());
    return 1;
  }
  return viz.run();
}
