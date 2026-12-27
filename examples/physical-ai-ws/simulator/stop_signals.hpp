#pragma once
#include <signal.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <thread>

namespace physical_ai::sim {

// sigtimedwait 은 맥에 없고, 맥의 sigpending 은 다른 스레드로 온 신호를 못 본다: 신호는 스레드 하나가 받아 센다. seconds 안에 멈추라는 신호가 오면 true
inline bool stop_asked(const sigset_t& asking, double seconds) {
  static std::atomic<int> asked{0};
  static const bool listening = (std::thread([asking] {
                                   for (int got = 0; sigwait(&asking, &got) == 0;) ++asked;
                                 }).detach(), true);
  (void)listening;
  const auto until = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
  while (asked == 0) {
    const std::chrono::duration<double> left = until - std::chrono::steady_clock::now();
    if (left.count() <= 0.0) return false;
    std::this_thread::sleep_for(std::min<std::chrono::duration<double>>(left, std::chrono::milliseconds(10)));
  }
  --asked;
  return true;
}

}  // namespace physical_ai::sim
