// 와이파이로 붙는 아이폰들 (SensorStream 앱) 의 카메라 · 깊이 · IMU 를 토픽으로 낸다. 화면은 run-viz-web.sh
//   팔을 움직이는 app 과 따로 돈다: 폰의 문은 암호가 없고 공유기의 누구나 붙을 수 있으니, 모터를 쥔 프로그램 안에 두지 않는다. 폰이 끊기거나 밀려도 팔의 주기는 그대로다
#include <pthread.h>

#include <csignal>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <stdexcept>
#include <string>

#include "phones/phones.hpp"
#include "srf_engine/app_config.hpp"
#include "srf_engine/context.hpp"
#include "srf_engine/util/args.hpp"

namespace {

int run(const srf_engine::Args& args, const sigset_t& stop) {
  const auto config = srf_engine::AppConfig::load(args.get("--config"));
  srf_engine::Context::Options options;
  options.name = options.network.name = args.get("--name", "phones");  // 둘 다 붙어 있으면 화면은 이름 순서로 첫 App 을 기준으로 잡는다: openarm 보다 뒤에 온다
  options.network.host = "127.0.0.1";  // 카메라 영상이라 이 컴퓨터 밖으로 내지 않는다 (폰이 붙는 문은 이것과 다르다: wifi_port)
  options.network.port = static_cast<std::uint16_t>(args.get("--port", 9020));
  options.network.compression_level = 0;  // 같은 컴퓨터의 화면으로만 간다
  if (!args.unknown().empty()) throw std::runtime_error("unknown argument: " + args.unknown().front());
  const auto phones = config.config("phones"), every = config.config("sensor_stream");
  if (!phones || !every) throw std::runtime_error("'phones' and 'sensor_stream' have to be in configs of the app.yaml");

  srf_engine::Context context(options);
  const openarm::Phones nodes(context, *phones, *every);
  for (const auto& [prefix, own] : phones->as_object()) std::printf("[phones] %s: in the app of this phone set the address of this computer and port %d\n", prefix.c_str(), static_cast<int>(own["wifi_port"].as_int()));
  std::fflush(stdout);
  int signal = 0;
  sigwait(&stop, &signal);
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  const srf_engine::Args args(argc, argv);
  if (args.help() || !args.value("--config")) {
    std::fprintf(stderr, "usage: phones --config configs/app.yaml [--name phones] [--port 9020]\n");
    return args.help() ? 0 : 2;
  }
  sigset_t stop;
  sigemptyset(&stop), sigaddset(&stop, SIGINT), sigaddset(&stop, SIGTERM);
  pthread_sigmask(SIG_BLOCK, &stop, nullptr);  // 스레드를 만들기 전에: sigwait 가 받는다
  try {
    return run(args, stop);
  } catch (const std::exception& error) {
    std::fprintf(stderr, "[phones] %s\n", error.what());
    return 1;
  }
}
