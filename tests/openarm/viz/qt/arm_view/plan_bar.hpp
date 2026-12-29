#pragma once
// OpenArm 탭 아래의 막대 (웹의 front/PlanBar.ts): 무엇을 계획했나, 그 시간을 지나가는 막대, 팔을 그리로 보내는 단추
#include <QFrame>
#include <QString>

#include <functional>
#include <optional>

class QComboBox;
class QLabel;
class QPushButton;
class QSlider;

namespace openarm::qt {

class PlanBar final : public QFrame {
 public:
  enum class Phase { Planning, Ready, Going, Failed };
  struct Shown {
    QString side, text;
    Phase phase = Phase::Planning;
    double time = 0.0, seconds = 0.0;
    bool playing = false;
  };

  explicit PlanBar(QWidget* parent = nullptr);

  std::function<void()> on_way;  // 길의 종류를 바꿨다
  std::function<void()> on_play;
  std::function<void(double time)> on_seek;
  std::function<void()> on_execute;
  std::function<void()> on_cancel;  // 가는 중이면 멈추기

  [[nodiscard]] bool straight() const;       // 곧게 가는 길 (아니면 관절 길). 이 컴퓨터에 기억한다
  void show_plan(const std::optional<Shown>& plan);  // 없으면 계획한 것이 없다

 private:
  QLabel *side_, *text_, *time_, *way_label_;
  QComboBox* way_;
  QPushButton *play_, *execute_, *cancel_;
  QSlider* slider_;
};

}  // namespace openarm::qt
