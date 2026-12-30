#pragma once
// 시뮬레이션의 시계가 서면 알아챈다: 모든 스레드의 스택을 파일로 남기고 알린다. 멈춘 까닭은 멈춘 그 자리에만 있다
#include <functional>
#include <string>
#include <thread>

namespace openarm_recycling {

class StallWatch {
 public:
  // clock: 시뮬레이션의 시각 (s), file: 스택을 적을 곳, patience: 실제로 이만큼 지나는 동안 시계가 그 20 분의 1 도 못 가면 선 것이다 (s), stalled: 적은 뒤에 한 번 부른다
  StallWatch(std::function<double()> clock, std::string file, double patience, std::function<void()> stalled);

 private:
  void run(const std::stop_token& stop) const;
  void write_stacks() const;

  const std::function<double()> clock_;
  const std::string file_;
  const double patience_;
  const std::function<void()> stalled_;
  std::jthread thread_;
};

}  // namespace openarm_recycling
