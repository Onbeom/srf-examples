// ROS 2 의 OpenArm 과 srf 를 잇는 app. 화면이 여기로 붙는다 (./run-bridge.sh)
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <string>
#include <thread>

#include "engine/engine.hpp"
#include "srf_engine/app_config.hpp"
#include "srf_engine/context.hpp"
#include "srf_engine/util/args.hpp"

namespace {
std::atomic<bool> g_stop{false};

int run(const srf_engine::Args& args) {
  const auto config = srf_engine::AppConfig::load(args.get("--config"));
  const std::string ros2 = args.get("--ros2", "ros2");
  srf_engine::Context::Options app;
  app.name = app.network.name = args.get("--name", "openarm");
  app.network.host = args.get("--bind", "127.0.0.1");
  app.network.port = static_cast<std::uint16_t>(args.get("--port", 9000));
  app.network.announce = app.network.host != "127.0.0.1";  // 밖에서 못 붙는 문은 밖에 알리지 않는다
  config.add_network(app.network);
  if (!args.unknown().empty()) {
    std::fprintf(stderr, "[bridge] unknown argument: %s\n", args.unknown().front().c_str());
    return 2;
  }
  const auto settings = config.config(ros2);
  if (!settings) {
    std::fprintf(stderr, "[bridge] '%s' is not in configs of the app.yaml\n", ros2.c_str());
    return 2;
  }
  const auto options = openarm::engine_options(*settings);
  if (!options.controllers.empty() && (app.network.host != "127.0.0.1" || !app.network.servers.empty()) && !app.network.security_on()) {
    std::fprintf(stderr, "[bridge] not started: '%s' lets this App move the arms, and --bind or network.servers without network.security lets others on the network do it. Turn network.security on in the app.yaml, or leave them out\n", ros2.c_str());
    return 2;
  }
  srf_engine::Context context(std::move(app));
  openarm::Engine engine(context, options);
  std::printf("[bridge] %s:%d · ROS domain %zu, %s · %s\n", args.get("--bind", "127.0.0.1").c_str(), args.get("--port", 9000), *options.bridge.domain_id, options.bridge.discovery_range.c_str(), options.controllers.empty() ? "read only" : "commands ON: this App can move the arms");
  std::fflush(stdout);
  while (!g_stop) std::this_thread::sleep_for(std::chrono::milliseconds(50));
  return 0;
}
}  // namespace

int main(int argc, char** argv) {
  const srf_engine::Args args(argc, argv);
  if (args.help() || !args.value("--config")) {
    std::fprintf(stderr, "usage: bridge --config configs/app.yaml [--ros2 ros2|ros2_rig] [--name openarm] [--port 9000] [--bind 127.0.0.1]\n");
    return args.help() ? 0 : 2;
  }
  std::signal(SIGINT, [](int) { g_stop = true; }), std::signal(SIGTERM, [](int) { g_stop = true; });
  try {
    return run(args);
  } catch (const std::exception& error) {
    std::fprintf(stderr, "[bridge] %s\n", error.what());
    return 1;
  }
}
