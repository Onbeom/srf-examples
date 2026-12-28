// 웹 화면: 두 팔의 모양과 좌표, 관절 값과 관절 움직이기 (front/). bridge 에 붙는다
#include <cstdio>
#include <string>
#include <utility>

#include "srf_engine/app.hpp"
#include "srf_engine/app_config.hpp"
#include "srf_tf_web_plugins.hpp"
#include "srf_viz/web/viz_web.hpp"
#include "srf_viz/web/viz_web_cli.hpp"
#include "srf_viz/web/viz_web_plugins.hpp"
#include "viz/web/arm_teleop.hpp"

int main(int argc, char** argv) {
  srf_viz::web::VizWebOptions options;
  options.overlay_root = OPENARM_VIZ_WEB_ROOT;
  bool help = false;
  std::string error;
  if (!srf_viz::web::parse_viz_web_options(argc, argv, options, help, error)) {
    std::fprintf(stderr, "[viz-web] %s\n", error.c_str());
    return 1;
  }
  if (help) return 0;

  srf_viz::web::VizWebPluginRegistry registry;
  registry.add("openarm", "OpenArm", "/openarm.js");
  srf_tf::viz::register_web_plugins(registry, {"tf"});
  srf_viz::web::register_web_plugins(registry, {"diagnostics"});

  srf_engine::Context::Options app_options;
  app_options.network.name = "viz_web";
  app_options.network.trust_known_apps = true;  // 붙은 bridge 에 팔 명령을 보낸다
  if (!options.robot_host.empty()) app_options.network.add_server(options.robot_host, options.robot_port, options.server_public_key);
  const auto config = options.config.empty() ? srf_engine::AppConfig() : srf_engine::AppConfig::load(options.config);
  app_options.packages = config.packages();  // URDF 메시 (/package/…)
  config.add_tool_network(app_options.network, false, options.security);
  const auto ros2 = config.config("ros2").value_or(srf_engine::Json::object());
  app_options.remappings = openarm::ArmTeleop::remappings(ros2);
  srf_engine::App app(nullptr, app_options);
  openarm::ArmTeleop teleop(app.context(), ros2);
  srf_viz::web::VizWeb web(std::move(options), std::move(registry), app.context());
  teleop.add_rpc(web.rpc());
  if (!web.initialize(error)) {
    std::fprintf(stderr, "[viz-web] %s\n", error.c_str());
    return 1;
  }
  return web.run();
}
