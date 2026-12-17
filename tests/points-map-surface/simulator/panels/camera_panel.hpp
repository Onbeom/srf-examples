#pragma once

// 시뮬레이터 창 오른쪽의 카메라 미리보기: RealSense 의 color · depth (recycling-ws 의 CameraPanel 과 같은 꼴). 장치가 마지막으로 낸 영상을 복사해 그린다.
#include <QImage>
#include <QLabel>
#include <QPixmap>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <cstdint>
#include <string>

#include "hardwares/realsense/simulator_realsense.hpp"

class CameraPanel final : public QWidget {
 public:
  CameraPanel(points_map_surface::sim::SimulatorRealSense& camera, const std::string& title) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(new QLabel(QString::fromStdString(title + " — color")));
    auto* color = picture(layout);
    layout->addWidget(new QLabel("depth  0.2 m (파랑) → 3.0 m (빨강)"));
    auto* depth = picture(layout);
    auto* timer = new QTimer(this);
    QObject::connect(timer, &QTimer::timeout, this, [&camera, color, depth] {
      if (const auto frame = camera.snapshot_color()) {
        const QImage image(frame->data.data(), static_cast<int>(frame->width), static_cast<int>(frame->height), static_cast<int>(frame->step), QImage::Format_RGB888);
        color->setPixmap(QPixmap::fromImage(image).scaled(color->size(), Qt::KeepAspectRatio));  // fromImage 가 복사한다
      }
      if (const auto frame = camera.snapshot_depth()) {
        const int w = static_cast<int>(frame->width), h = static_cast<int>(frame->height);
        QImage shade(w, h, QImage::Format_RGB888);
        for (int y = 0; y < h; ++y) {
          std::uint8_t* row = shade.scanLine(y);
          for (int x = 0; x < w; ++x) {
            const std::size_t at = (static_cast<std::size_t>(y) * w + x) * 2;
            const int millimeters = frame->data[at] | frame->data[at + 1] << 8;
            const double k = std::clamp((millimeters - 200) / 2800.0, 0.0, 1.0);  // 0.2 m → 3.0 m
            const QColor c = millimeters == 0 ? QColor(0, 0, 0) : QColor::fromHsvF((1.0 - k) * 2.0 / 3.0, 1.0, 1.0);  // 파랑 (가까움) → 빨강 (멂)
            row[x * 3] = static_cast<std::uint8_t>(c.red()), row[x * 3 + 1] = static_cast<std::uint8_t>(c.green()), row[x * 3 + 2] = static_cast<std::uint8_t>(c.blue());
          }
        }
        depth->setPixmap(QPixmap::fromImage(shade).scaled(depth->size(), Qt::KeepAspectRatio));
      }
    });
    timer->start(50);
  }

 private:
  static QLabel* picture(QVBoxLayout* layout) {
    auto* label = new QLabel;
    label->setFixedSize(280, 210);
    label->setStyleSheet("background: #000;");
    layout->addWidget(label);
    return label;
  }
};
