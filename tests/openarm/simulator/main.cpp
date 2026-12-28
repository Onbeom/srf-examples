// 시뮬레이터 app: 물리 속의 OpenArm 에 진짜와 같은 노드를 돌린다 (engine/robot). 창은 없다: 화면은 run-viz-web.sh
#include <pthread.h>

#include <csignal>
#include <cstdio>
#include <exception>
#include <fstream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>

#include "engine/robot.hpp"
#include "openarm_srf/simulator/simulated_openarm.hpp"
#include "srf_engine/app.hpp"
#include "srf_engine/app_config.hpp"
#include "srf_engine/time/time.hpp"
#include "srf_engine/util/args.hpp"
#include "srf_simulator/config/world_config.hpp"
#include "srf_simulator/robots/arm_robot.hpp"
#include "srf_simulator/runner.hpp"
#include "srf_simulator/simulator.hpp"

namespace {

std::string text_of(const std::string& path) {
  std::ifstream file(path);
  std::stringstream text;
  if (!(text << file.rdbuf())) throw std::runtime_error("cannot read " + path);
  return text.str();
}

int run(const srf_engine::Args& args, const sigset_t& stop) {
  const auto config = srf_engine::AppConfig::load(args.get("--config"));
  srf_engine::Context::Options options;
  options.name = options.network.name = args.get("--name", "openarm");
  options.network.host = args.get("--bind", "127.0.0.1");
  options.network.port = static_cast<std::uint16_t>(args.get("--port", 9000));
  options.network.announce = options.network.host != "127.0.0.1";  // 밖에서 못 붙는 문은 밖에 알리지 않는다
  config.add_network(options.network);
  options.time_source = std::make_shared<srf_engine::SimulatedTimeSource>();
  const std::string world_file = args.get("--world");
  if (!args.unknown().empty()) throw std::runtime_error("unknown argument: " + args.unknown().front());

  const auto paths = srf_simulator::with_simulator_package(config.paths());
  const auto settings = srf_simulator::WorldConfig::load(world_file, paths);
  if (settings.robots.size() != 1) throw std::runtime_error(world_file + ": one robot is needed");
  srf_simulator::World world(settings, srf_simulator::robots::make_robot);
  auto& body = dynamic_cast<srf_simulator::robots::ArmRobot&>(*world.find(settings.robots.front().name));
  body.set_manual_arm(false);  // 처음부터 제어기의 명령을 듣는다

  const auto arms = config.config("arms");
  if (!arms) throw std::runtime_error("'arms' is not in configs of the app.yaml");
  const std::string urdf = text_of(settings.robots.front().object.urdf);
  srf_engine::App app(nullptr, options);
  openarm_srf::simulator::SimulatedOpenArm device(openarm_srf::openarm_joints(urdf, (*arms)["limits"]["rad_per_s"].as_double(), (*arms)["limits"]["m_per_s"].as_double()));
  srf_simulator::Simulator simulator(world);
  simulator.add_plugin(device, simulator.add_robot(body, app));
  openarm::Robot robot(app.context(), device, openarm::robot_options(*arms, urdf));
  simulator.start();
  robot.start();
  std::printf("[simulator] %s:%d · %zu motors · %s\n", options.network.host.c_str(), args.get("--port", 9000), device.joints().size(), world_file.c_str());
  std::fflush(stdout);
  int signal = 0;
  sigwait(&stop, &signal);
  simulator.stop();
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  const srf_engine::Args args(argc, argv);
  if (args.help() || !args.value("--config") || !args.value("--world")) {
    std::fprintf(stderr, "usage: simulator --config configs/app.yaml --world configs/worlds/stand.yaml [--name openarm] [--port 9000] [--bind 127.0.0.1]\n");
    return args.help() ? 0 : 2;
  }
  sigset_t stop;
  sigemptyset(&stop), sigaddset(&stop, SIGINT), sigaddset(&stop, SIGTERM);
  pthread_sigmask(SIG_BLOCK, &stop, nullptr);  // 스레드를 만들기 전에: sigwait 가 받는다
  try {
    return run(args, stop);
  } catch (const std::exception& error) {
    std::fprintf(stderr, "[simulator] %s\n", error.what());
    return 1;
  }
}
