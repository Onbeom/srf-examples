#pragma once
// 위젯의 모양: 색은 웹의 assets/style.css 와 같다
#include <QString>
#include <QWidget>

#include "srf_viz/core/tone.hpp"

namespace openarm::qt {

// 같은 것을 또 주면 아무 일도 하지 않는다: setStyleSheet 는 비싸다
inline void look(QWidget* widget, const QString& style) {
  if (widget->styleSheet() != style) widget->setStyleSheet(style);
}

inline const char* color_of(srf_viz::core::Tone tone) {
  using srf_viz::core::Tone;
  switch (tone) {
    case Tone::Good: return "color: #54d18c;";
    case Tone::Warn: return "color: #ffb36b;";
    case Tone::Error: return "color: #ff6b6b;";
    case Tone::Dim: return "color: #7f8ea3;";
    default: return "";
  }
}

}  // namespace openarm::qt
