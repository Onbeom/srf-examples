#pragma once
// 겉그림을 물건마다 새로 그린다: 바탕 · 띠 · 얼룩 · 상표 모양 · 지어낸 낱말 · 바코드. 글꼴을 쓰므로 QGuiApplication 이 있어야 한다
//   바둑판 · 물방울 격자 · 빗금은 그리지 않는다: test_new 의 그림이다
#include <QColor>
#include <QImage>
#include <QPainter>

#include <filesystem>

#include "prints/print_source.hpp"

namespace openarm_recycling {

class PrintMaker : public PrintSource {
 public:
  PrintMaker(const srf_engine::Json& values, std::filesystem::path folder);  // values: 설정의 items/prints · folder: PNG 를 쓸 곳
  Print next(Dice& dice) override;
  Print page(Dice& dice) override;

 private:
  Print save(const QImage& image, Print print);
  QColor color(Dice& dice) const;
  QString word(Dice& dice) const;
  void background(QPainter& paint, const QColor& main, const QColor& second, Dice& dice) const;
  void blobs(QPainter& paint, const QColor& color, Dice& dice) const;
  void logo(QPainter& paint, const QColor& color, const QColor& ink, double x, Dice& dice) const;
  void words(QPainter& paint, const QColor& ink, double x, Dice& dice) const;
  void small_print(QPainter& paint, double x, Dice& dice) const;

  srf_engine::Json values_;
  std::filesystem::path folder_;
  int made_ = 0;
};

}  // namespace openarm_recycling
