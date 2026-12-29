#pragma once
// 토크 단추. 켜는 것은 한 번, 푸는 것은 두 번 누른다 (팔이 떨어진다): 첫 번째 뒤 3 초 안에 한 번 더. 두 번 딸깍한 것은 한 번으로 본다
#include <QPushButton>

#include <chrono>
#include <functional>
#include <optional>

namespace openarm::qt {

class TorqueButton final : public QPushButton {
 public:
  struct Words {  // 글의 키
    const char *on, *off, *sure, *unknown;
  };
  TorqueButton(Words words, std::function<void(bool)> turn, QWidget* parent = nullptr);
  void show_torque(std::optional<bool> on);  // 자주 부른다. 모르면 누를 수 없다

 private:
  using Clock = std::chrono::steady_clock;
  void press();
  [[nodiscard]] bool asking() const { return Clock::now() - asked_ < std::chrono::seconds(3); }

  Words words_;
  std::function<void(bool)> turn_;
  std::optional<bool> on_;
  Clock::time_point asked_{};
};

}  // namespace openarm::qt
