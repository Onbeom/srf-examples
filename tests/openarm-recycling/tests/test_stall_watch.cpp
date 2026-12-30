// 시계가 서면 멈춘 자리의 스택이 파일에 남는다. 느리게라도 가는 시계는 그냥 둔다
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>

#include "stall_watch.hpp"

using namespace openarm_recycling;

namespace {
void check(bool ok, const char* what) {
  if (!ok) std::fprintf(stderr, "failed: %s\n", what), std::exit(1);
}
}  // namespace

std::atomic<bool> done{false};
__attribute__((noinline)) void spins_here() {
  while (!done) {}
}

int main() {
  const auto file = (std::filesystem::temp_directory_path() / ("test_stall_watch_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))).string();
  std::atomic<double> time{0.0};
  std::atomic<int> told{0};
  std::thread stuck(spins_here);
  {
    const StallWatch watch([&] { return time.load(); }, file, 0.3, [&] { ++told; });
    for (int i = 0; i < 100; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10)), time = time + 0.005;
    check(told == 0, "a slow clock is not a stall");
    for (int i = 0; i < 3000 && told == 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  done = true, stuck.join();
  check(told == 1, "a clock that stands is told once");
  std::ifstream in(file);
  const std::string text{std::istreambuf_iterator<char>(in), {}};
  if (std::system("command -v gdb > /dev/null") == 0) check(text.find("spins_here") != std::string::npos, "the stack of the stuck thread is in the file");
  std::filesystem::remove(file);
  std::puts("ok");
}
