// 시뮬레이터 app: 벨트 줄과 OpenArm 두 대. 로봇마다 진짜와 같은 노드가 제 App 에서 돈다
//   --seconds 를 주면 그만큼을 되는 대로 빠르게 돌고 끝난다 (--pictures 폴더: 끝에 그림을 쓴다). 안 주면 실시간으로, Ctrl-C 까지
#include <QGuiApplication>
#include <pthread.h>

#include <chrono>
#include <csignal>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <stdexcept>
#include <string>

#include "belt_line.hpp"
#include "srf_engine/app_config.hpp"
#include "srf_engine/util/args.hpp"
#include "view/line_camera.hpp"

namespace {

using namespace openarm_recycling;

int run(const srf_engine::Args& args, const sigset_t& stop) {
  const auto config = srf_engine::AppConfig::load(std::filesystem::absolute(args.get("--config")).string());  // packages 의 상대 경로가 다른 폴더의 파일에서도 맞게
  BeltLineOptions options;
  options.world_file = args.get("--world");
  options.layout = args.get("--layout");
  options.seed = args.get("--seed", options.seed);
  options.host = args.get("--bind", options.host);
  options.port = args.get("--port", options.port);
  const double seconds = args.get("--seconds", 0.0);
  const std::string pictures = args.get("--pictures");
  if (!args.unknown().empty()) throw std::runtime_error("unknown argument: " + args.unknown().front());

  BeltLine line(config, options);
  if (seconds <= 0.0) {
    line.start();
    std::printf("[simulator] %zu robots from %s:%d on, belt running. Ctrl-C ends it\n", line.robots().size(), options.host.c_str(), options.port), std::fflush(stdout);
    int signal = 0;
    sigwait(&stop, &signal);
    line.stop();
  } else {
    const auto began = std::chrono::steady_clock::now();
    line.run(seconds);
    std::printf("[simulator] %.0f s of the line in %.1f s\n", seconds, std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count());
  }
  std::fputs(line.report().c_str(), stdout);
  for (const auto& robot : line.robots()) if (const auto why = robot->device().stopped_by(); !why.empty()) std::printf("[simulator] %s stopped by itself: %s\n", robot->body().name.c_str(), why.c_str());
  if (pictures.empty()) return 0;
  std::filesystem::create_directories(pictures);
  const LineCamera camera(line, config.config("line").value()["views"]);
  for (const auto& view : camera.views()) camera.take(view, pictures + "/" + view + ".png");
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  const srf_engine::Args args(argc, argv);
  if (args.help() || !args.value("--config") || !args.value("--world")) {
    std::fprintf(stderr, "usage: simulator --config artifacts/app.yaml --world configs/worlds/line.yaml [--layout NAME] [--seed 1] [--seconds 60 [--pictures DIR]] [--port 9000] [--bind 127.0.0.1]\n");
    return args.help() ? 0 : 2;
  }
  sigset_t stop;
  sigemptyset(&stop), sigaddset(&stop, SIGINT), sigaddset(&stop, SIGTERM);
  if (!args.value("--seconds")) pthread_sigmask(SIG_BLOCK, &stop, nullptr);  // 스레드를 만들기 전에: sigwait 가 받는다. --seconds 는 기다리지 않으니 신호가 그대로 끝낸다
  if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM")) qputenv("QT_QPA_PLATFORM", "offscreen");  // 창을 열지 않는다
  const QGuiApplication app(argc, argv);
  try {
    return run(args, stop);
  } catch (const std::exception& error) {
    std::fprintf(stderr, "[simulator] %s\n", error.what());
    return 1;
  }
}
