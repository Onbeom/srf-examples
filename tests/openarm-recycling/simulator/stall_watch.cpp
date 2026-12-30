#include "stall_watch.hpp"

#include <sys/prctl.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <utility>

namespace openarm_recycling {

StallWatch::StallWatch(std::function<double()> clock, std::string file, double patience, std::function<void()> stalled)
    : clock_(std::move(clock)), file_(std::move(file)), patience_(patience), stalled_(std::move(stalled)), thread_([this](const std::stop_token& stop) { run(stop); }) {}

void StallWatch::run(const std::stop_token& stop) const {
  using Clock = std::chrono::steady_clock;
  double seen = clock_();
  auto since = Clock::now();
  while (!stop.stop_requested()) {
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    const double waited = std::chrono::duration<double>(Clock::now() - since).count();
    if (waited < patience_) continue;
    if (const double now = clock_(); now - seen < patience_ / 20.0) return write_stacks(), stalled_();
    else seen = now, since = Clock::now();
  }
}

// 제 스택은 gdb 가 읽는다. 아이는 어버이를 못 들여다보므로 그동안만 허락한다
void StallWatch::write_stacks() const {
  prctl(PR_SET_PTRACER, PR_SET_PTRACER_ANY);
  const std::string command = "timeout 60 gdb -p " + std::to_string(getpid()) + " -batch -ex 'set debuginfod enabled off' -ex 'thread apply all bt 40' > '" + file_ + "' 2>&1 < /dev/null";
  if (std::system(command.c_str()) != 0) std::fprintf(stderr, "[simulator] gdb did not read the stacks\n");
  prctl(PR_SET_PTRACER, 0);
}

}  // namespace openarm_recycling
